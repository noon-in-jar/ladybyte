#pragma once
#include <ladybyte/application/export.h>
#include <ladybyte/core/math/types.h>
#include <ladybyte/graphics.h>
#include <ladybyte/platform.h>
#include <ladybyte/ui.h>

#include <chrono>
#include <functional>
#include <map>

/// Main-thread desktop hosting and scheduling.
namespace ladybyte::application {
  /// Owns a UI context for one externally owned window.
  class LB_APPLICATION_API WindowUiHost {
    public:
      /// Borrow the live window for input and software presentation.
      explicit WindowUiHost(platform::Window&);

      /// Return the platform lookup key.
      platform::WindowId id() const {
        return id_;
      }

      /// Borrow the tree until host destruction.
      ui::Context& ui() {
        return ui_;
      }

      /// @return True after presentation, false for a clean frame, or an error string.
      [[nodiscard]] core::Result<bool, std::string> renderIfNeeded();

    private:
      void onEvent(const platform::PlatformEvent&);
      void syncSize();
      platform::WindowId id_;
      graphics::Surface surface_;
      ui::Context ui_;
      float scale_ = 1;
      math::Vec2 toLogical_{1, 1};
      core::EventConnection connection_;
  };

  /// Owns the platform manager, timers and window hosts.
  class LB_APPLICATION_API Application {
      using Clock = std::chrono::steady_clock;

    public:
      /// Queue a one-shot callback on the main thread.
      /// @param delay Time relative to the steady clock now.
      /// @param callback Owned callable. Empty callbacks are ignored.
      void scheduleAfter(std::chrono::milliseconds delay, std::function<void()> callback);
      /// @param descriptor Creation options copied or consumed during the call.
      /// @return Borrowed host until closure or application destruction, or an error string.
      [[nodiscard]] core::Result<WindowUiHost*, std::string> createWindow(
        const platform::WindowDescriptor& descriptor = {});
      /// Poll and paint until quit or no windows remain. Returns wait or render errors.
      [[nodiscard]] core::Result<void, std::string> run();

    private:
      platform::ContextManager manager_;
      std::multimap<Clock::time_point, std::function<void()>> timers_;
      std::vector<std::unique_ptr<WindowUiHost>> hosts_;
  };
}  // namespace ladybyte::application
