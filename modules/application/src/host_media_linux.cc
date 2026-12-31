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
    class PortalPreference {
      portal::Gio api_;
      std::unique_ptr<portal::Cancellable,void(*)(void*)> cancellation_{api_.makeCancellable(),api_.unrefObject};
      std::mutex mutex_;
      std::condition_variable ready_;
      bool pending_{};
      std::optional<bool> latest_;
      std::jthread worker_;

      void run(std::stop_token stop) {
        std::unique_lock lock(mutex_);
        while(!stop.stop_requested()) {
          ready_.wait(lock,[&]{return stop.stop_requested()||pending_;});
          if(stop.stop_requested())break;
          pending_=false;
          lock.unlock();
          auto value=api_.read(cancellation_.get());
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
      std::optional<bool> request() {
        std::lock_guard lock(mutex_);
        pending_=true;
        ready_.notify_one();
        return latest_;
      }
    };

    // Accessed only from the SDL main thread. The worker owns its actual
    // D-Bus requests; rendering consumes only the last completed value.
    std::unique_ptr<PortalPreference> preference;
  }

  std::optional<bool> readNativeReducedMotion() noexcept {
    // Don't autolaunch a session bus for a headless/no-session process.
    const auto* address=std::getenv("DBUS_SESSION_BUS_ADDRESS");
    if(!address||!*address)return {};
    try {
      if(!preference)preference=std::make_unique<PortalPreference>();
      return preference->request();
    } catch(...) {return {};}
  }
  // Other native OS sources are connected separately; absence is unknown.
  css::MediaAccessibilityPreferences readNativeAccessibilityPreferences() noexcept { return {}; }
  void resetNativeHostMedia() noexcept {preference.reset();}
}
