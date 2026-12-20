#pragma once
#include <ladybyte/application/export.h>
#include <ladybyte/core/math/types.h>
#include <ladybyte/graphics.h>
#include <ladybyte/platform.h>
#include <ladybyte/ui.h>

#include <chrono>
#include <functional>
#include <map>

namespace ladybyte::application {
  class LB_APPLICATION_API WindowUiHost {
    public:
      explicit WindowUiHost(platform::Window&);

      platform::WindowId id() const {
        return id_;
      }

      ui::Context& ui() {
        return ui_;
      }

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

  class LB_APPLICATION_API Application {
      using Clock = std::chrono::steady_clock;

    public:
      // Main-thread one-shot callbacks run before the next due frame.
      void scheduleAfter(std::chrono::milliseconds delay, std::function<void()> callback);
      // The returned host expires when its window is closed during polling.
      [[nodiscard]] core::Result<WindowUiHost*, std::string> createWindow(
        const platform::WindowDescriptor& descriptor = {});
      [[nodiscard]] core::Result<void, std::string> run();

    private:
      platform::ContextManager manager_;
      std::multimap<Clock::time_point, std::function<void()>> timers_;
      std::vector<std::unique_ptr<WindowUiHost>> hosts_;
  };
}  // namespace ladybyte::application
