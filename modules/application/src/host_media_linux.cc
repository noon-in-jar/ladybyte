#include "host_media.h"
#include "host_media_portal.h"

#include <condition_variable>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <thread>

namespace ladybyte::application::detail {
  namespace {
    struct PortalSnapshot {
      std::optional<bool> motion;
      css::MediaAccessibilityPreferences accessibility;
    };
    class PortalPreference {
      portal::Gio api_;
      std::unique_ptr<portal::Cancellable,void(*)(void*)> cancellation_{api_.makeCancellable(),api_.unrefObject};
      std::mutex mutex_;
      std::condition_variable ready_;
      bool pending_{};
      PortalSnapshot latest_;
      std::optional<ReducedMotionSampler::Clock::time_point> requestedAt_;
      std::jthread worker_;

      void run(std::stop_token stop) {
        std::unique_lock lock(mutex_);
        while(!stop.stop_requested()) {
          ready_.wait(lock,[&]{return stop.stop_requested()||pending_;});
          if(stop.stop_requested())break;
          pending_=false;
          lock.unlock();
          PortalSnapshot value;
          value.motion=api_.read(cancellation_.get(),"reduced-motion");
          value.accessibility.contrast=increasedContrast(api_.read(cancellation_.get(),"contrast"));
          // The appearance portal does not define reduced transparency.
          lock.lock();
          latest_=value;
        }
      }

    public:
      PortalPreference() {
        if(!cancellation_)throw std::runtime_error("Portal cancellable unavailable");
        worker_=std::jthread([this](std::stop_token stop){run(stop);});
      }
      ~PortalPreference() {
        worker_.request_stop();
        api_.cancel(cancellation_.get());
        // Take the same mutex used by wait() to avoid a lost wake on stop.
        {std::lock_guard lock(mutex_);pending_=true;}
        ready_.notify_one();
        if(worker_.joinable())worker_.join();
      }
      PortalSnapshot request() {
        std::lock_guard lock(mutex_);
        const auto now=ReducedMotionSampler::Clock::now();
        // Both samplers request the same coherent pair. Keep one pending
        // refresh at most, with no second query for the other preference.
        if(!requestedAt_||now-*requestedAt_>=ReducedMotionSampler::interval) {
          requestedAt_=now;
          pending_=true;
          ready_.notify_one();
        }
        return latest_;
      }
    };

    // Accessed only from the SDL main thread. The worker owns its actual
    // D-Bus requests; rendering consumes only the last completed value.
    std::unique_ptr<PortalPreference> preference;
  }

  static PortalSnapshot readPortalPreferences() noexcept {
    // Don't autolaunch a session bus for a headless/no-session process.
    const auto* address=std::getenv("DBUS_SESSION_BUS_ADDRESS");
    if(!address||!*address)return {};
    try {
      if(!preference)preference=std::make_unique<PortalPreference>();
      return preference->request();
    } catch(...) {return {};}
  }
  std::optional<bool> readNativeReducedMotion() noexcept {
    return readPortalPreferences().motion;
  }
  css::MediaAccessibilityPreferences readNativeAccessibilityPreferences() noexcept {
    return readPortalPreferences().accessibility;
  }
  void resetNativeHostMedia() noexcept {preference.reset();}
}
