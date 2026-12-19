#pragma once

#include <ladybyte/core/events/event_dispatcher.h>
#include <ladybyte/core/result.h>
#include <ladybyte/platform/error.h>
#include <ladybyte/platform/window_id.h>

#include <optional>
#include <string_view>

namespace ladybyte::platform {
  class Window {
    public:
      virtual ~Window() = default;

      Window(const Window&) = delete;
      Window& operator=(const Window&) = delete;

      Window(Window&&) = delete;
      Window& operator=(Window&&) = delete;

      [[nodiscard]]
      virtual WindowId getId() const noexcept = 0;

      [[nodiscard]]
      virtual std::optional<WindowId> getParent() const noexcept = 0;

      virtual core::Result<void, Error> show() = 0;

      virtual core::Result<void, Error> hide() = 0;

      virtual void requestClose() noexcept = 0;

      virtual core::Result<void, Error> startTextInput() = 0;
      virtual core::Result<void, Error> stopTextInput() = 0;

      virtual core::Result<void, Error> setTitle(std::string_view title) = 0;

      virtual core::Result<void, Error> setSize(int width, int height) = 0;

      [[nodiscard]]
      virtual bool isVisible() const noexcept = 0;

      [[nodiscard]] core::EventDispatcher& getEventDispatcher() noexcept {
        return dispatcher_;
      }

    protected:
      Window() = default;

    private:
      core::EventDispatcher dispatcher_;
  };
}  // namespace ladybyte::platform
