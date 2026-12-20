#pragma once

#include <ladybyte/core/events/event_dispatcher.h>
#include <ladybyte/core/result.h>
#include <ladybyte/platform/error.h>
#include <ladybyte/platform/window_decoration.h>
#include <ladybyte/platform/window_id.h>

#include <optional>
#include <string_view>

namespace ladybyte::platform {
  /// Context-owned main-thread window. Recheck its ID after polling.
  class Window {
    public:
      virtual ~Window() = default;

      Window(const Window&) = delete;
      Window& operator=(const Window&) = delete;

      Window(Window&&) = delete;
      Window& operator=(Window&&) = delete;

      /// Return the non-owning lookup key.
      [[nodiscard]]
      virtual WindowId getId() const noexcept = 0;

      /// Return the parent ID, if present.
      [[nodiscard]]
      virtual std::optional<WindowId> getParent() const noexcept = 0;

      /// Request visibility from the window manager.
      virtual core::Result<void, Error> show() = 0;

      /// Request a hidden window.
      virtual core::Result<void, Error> hide() = 0;

      /// Check a capability for the current driver, frame and role.
      virtual bool supports(WindowDecorationCapability capability) const noexcept = 0;
      /// Change the frame outside fullscreen. Unsupported modes return UnsupportedOperation.
      virtual core::Result<void, Error> setDecoration(WindowDecoration decoration) = 0;
      /// Read the active mode or a platform error.
      virtual core::Result<WindowDecoration, Error> getDecoration() const = 0;
      /// Request a native control state on macOS.
      virtual core::Result<void, Error> setButtonState(WindowButton button,
        WindowButtonState state) = 0;
      /// Read the native control state if available.
      virtual core::Result<WindowButtonState, Error> getButtonState(WindowButton button) const = 0;
      /// Read bounds in client-relative window units.
      virtual core::Result<WindowBounds, Error> getButtonBounds(WindowButton button) const = 0;
      /// Apply supported fields together.
      virtual core::Result<void, Error> setTitleBarStyle(const TitleBarStyle& style) = 0;
      /// Return the last accepted configuration when available.
      virtual core::Result<TitleBarStyle, Error> getTitleBarStyle() const = 0;
      /// Read bounds in client-relative window units.
      virtual core::Result<WindowBounds, Error> getTitleBarBounds() const = 0;
      /// Read native title height in window units.
      virtual core::Result<int, Error> getTitleBarHeight() const = 0;
      /// Own the callback until replaced, cleared with an empty callable or destroyed.
      virtual core::Result<void, Error> setHitTestCallback(HitTestCallback callback) = 0;
      /// Request an asynchronous native move on Windows.
      virtual core::Result<void, Error> beginSystemMove() = 0;
      /// Request native resizing from the specified edge on Windows.
      virtual core::Result<void, Error> beginSystemResize(ResizeEdge edge) = 0;
      /// Request the system menu at a client-relative position.
      virtual core::Result<void, Error> showSystemMenu(Point position) = 0;

      /// Schedule closure without synthesizing a native close event.
      virtual void requestClose() noexcept = 0;

      /// Enable committed text and composition input.
      virtual core::Result<void, Error> startTextInput() = 0;
      /// Stop text input for this window.
      virtual core::Result<void, Error> stopTextInput() = 0;

      /// Set the title from a borrowed string without embedded NULs.
      virtual core::Result<void, Error> setTitle(std::string_view title) = 0;

      /// Request positive logical dimensions. The compositor can override the request.
      virtual core::Result<void, Error> setSize(int width, int height) = 0;

      /// True when the SDL hidden flag is clear, regardless of occlusion.
      [[nodiscard]]
      virtual bool isVisible() const noexcept = 0;

      /// Borrow the dispatcher until window destruction.
      [[nodiscard]] core::EventDispatcher& getEventDispatcher() noexcept {
        return dispatcher_;
      }

    protected:
      Window() = default;

    private:
      core::EventDispatcher dispatcher_;
  };
}  // namespace ladybyte::platform
