#pragma once

#include <ladybyte/ui/context.h>
#include <chrono>
#include <optional>
#include <utility>

namespace ladybyte::application::detail {
  // The actual OS preference, not the current theme or animation state.
  // Unsupported or unreadable hosts return an absent value.
  std::optional<bool> readNativeReducedMotion() noexcept;
  void resetNativeHostMedia() noexcept;

  // One main-thread sample is shared by all SDL windows, including windows
  // created outside Application. The event loop already wakes periodically;
  // no new timer, event filter or per-window OS lookup is needed.
  class ReducedMotionSampler {
    public:
      using Clock = std::chrono::steady_clock;
      static constexpr auto interval = std::chrono::seconds{1};

      template<class Reader>
      std::optional<bool> sample(Clock::time_point now, Reader&& reader) {
        if (!sampledAt_ || now - *sampledAt_ >= interval) {
          latest_ = std::forward<Reader>(reader)();
          sampledAt_ = now;
        }
        return latest_;
      }

      template<class Reader>
      void refresh(ui::Context& context, Clock::time_point now, Reader&& reader) {
        // Always deliver the cached snapshot: new/previously hidden windows
        // may not have received the last preference change.
        context.setHostReducedMotion(sample(now, std::forward<Reader>(reader)));
      }

      void reset() noexcept { sampledAt_.reset(); latest_.reset(); }

    private:
      std::optional<Clock::time_point> sampledAt_;
      std::optional<bool> latest_;
  };

  void refreshHostMedia(ui::Context&);
  void resetHostMedia() noexcept;
}
