#include "decoration.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_timer.h>

#include <string_view>

namespace ladybyte::platform::sdl3 {
  using Capability = WindowDecorationCapability;

  bool Window::supports(Capability capability) const noexcept {
    const auto flags = SDL_GetWindowFlags(nativeHandle());
    const char* name = SDL_GetCurrentVideoDriver();
    if (!name || (flags & (SDL_WINDOW_POPUP_MENU | SDL_WINDOW_TOOLTIP))) {
      return false;
    }
    const std::string_view driver(name);
    if (driver != "windows" && driver != "cocoa" && driver != "wayland" && driver != "x11") {
      return false;
    }
    switch (capability) {
      case Capability::NativeDecoration:
      case Capability::FramelessDecoration:
      case Capability::CustomHitTesting:
        return true;
      case Capability::SystemMenu:
        return driver == "windows" || driver == "wayland";
#if defined(SDL_PLATFORM_MACOS)
      case Capability::ExtendedClientArea:
        return true;
      case Capability::TitleVisibility:
      case Capability::TransparentTitleBar:
      case Capability::NativeButtonBounds:
      case Capability::NativeButtonVisibility:
      case Capability::NativeButtonState:
        return !(flags & SDL_WINDOW_BORDERLESS);
#elif defined(SDL_PLATFORM_WIN32)
      case Capability::SystemMove:
        return true;
      case Capability::SystemResize:
        return flags & SDL_WINDOW_RESIZABLE;
      case Capability::NativeButtonBounds:
        return !(flags & SDL_WINDOW_BORDERLESS);
      case Capability::CustomTitleBarColor:
        return !(flags & SDL_WINDOW_BORDERLESS) && supportsColors(nativeHandle());
#endif
      default:
        return false;
    }
  }

  void Window::updateInsets() {
    if (!supports(Capability::NativeDecoration)) {
      return;
    }
    std::array<int, 4> values{};
    if (!SDL_GetWindowBordersSize(nativeHandle(), &values[0], &values[1], &values[2], &values[3])) {
      return;
    }
    if (insets_ && *insets_ != values) {
      enqueue(WindowFrameInsetsChangedEvent{});
    }
    insets_ = values;
  }

  void Window::enqueue(Change change) {
    std::visit(
      [this](auto& event) {
        event.timestampNs = SDL_GetTicksNS();
        event.windowId = getId();
      },
      change);
    changes_.push_back(std::move(change));
  }

  core::Result<WindowDecoration, Error> Window::getDecoration() const {
    if (!supports(Capability::NativeDecoration)) {
      return unsupported();
    }
    if (SDL_GetWindowFlags(nativeHandle()) & SDL_WINDOW_BORDERLESS) {
      return WindowDecoration::Frameless;
    }
#if defined(SDL_PLATFORM_MACOS)
    if (extended(nativeHandle())) {
      return WindowDecoration::Extended;
    }
#endif
    return WindowDecoration::Native;
  }

  core::Result<void, Error> Window::setDecoration(WindowDecoration decoration) {
    auto current = getDecoration();
    if (!current
      || (decoration == WindowDecoration::Extended && !supports(Capability::ExtendedClientArea))) {
      return unsupported();
    }
    if (decoration != WindowDecoration::Native && decoration != WindowDecoration::Frameless
      && decoration != WindowDecoration::Extended) {
      return unsupported();
    }
    if (*current == decoration) {
      return {};
    }
    if (SDL_GetWindowFlags(nativeHandle()) & SDL_WINDOW_FULLSCREEN) {
      return failed("Cannot change decoration in fullscreen.");
    }
    bool bordered = decoration != WindowDecoration::Frameless;
    if (!SDL_SetWindowBordered(nativeHandle(), bordered)) {
      return failed(SDL_GetError());
    }
#if defined(SDL_PLATFORM_MACOS)
    setExtended(nativeHandle(), decoration == WindowDecoration::Extended);
#endif
    if (getDecoration() != decoration) {
      return failed("Decoration was not applied.");
    }
    WindowDecorationChangedEvent event;
    event.decoration = decoration;
    enqueue(event);
    enqueue(WindowTitleBarChangedEvent{});
    return {};
  }

  core::Result<void, Error> Window::setButtonState(WindowButton button, WindowButtonState state) {
#if defined(SDL_PLATFORM_MACOS)
    auto previous = getButtonState(button);
    if (!previous) {
      return std::unexpected(previous.error());
    }
    if (*previous == state) {
      return {};
    }
    auto result = applyButton(nativeHandle(), button, state);
    if (!result) {
      return result;
    }
    WindowButtonStateChangedEvent event;
    event.button = button;
    event.state = state;
    enqueue(event);
    return {};
#else
    return unsupported();
#endif
  }

#if !defined(SDL_PLATFORM_MACOS) && !defined(SDL_PLATFORM_WIN32)
  core::Result<WindowButtonState, Error> Window::getButtonState(WindowButton) const {
    return unsupported();
  }

  core::Result<WindowBounds, Error> Window::getButtonBounds(WindowButton) const {
    return unsupported();
  }
#endif

  core::Result<TitleBarStyle, Error> Window::getTitleBarStyle() const {
    if (!supports(Capability::CustomTitleBarColor) && !supports(Capability::TitleVisibility)) {
      return unsupported();
    }
    return style_;
  }

  core::Result<void, Error> Window::setTitleBarStyle(const TitleBarStyle& style) {
#if defined(SDL_PLATFORM_MACOS) || defined(SDL_PLATFORM_WIN32)
    if (!getTitleBarStyle() || style.height || !style.showIcon) {
      return unsupported();
    }
    if (style_ == style) {
      return {};
    }
    auto result = applyStyle(nativeHandle(), style, style_);
    if (!result) {
      return result;
    }
    style_ = style;
    enqueue(WindowTitleBarChangedEvent{});
    return {};
#else
    return unsupported();
#endif
  }

#if !defined(SDL_PLATFORM_MACOS) && !defined(SDL_PLATFORM_WIN32)
  core::Result<WindowBounds, Error> Window::getTitleBarBounds() const {
    auto mode = getDecoration();
    if (!mode) {
      return unsupported();
    }
    if (*mode == WindowDecoration::Frameless) {
      return WindowBounds{};
    }
    int top, width;
    if (!SDL_GetWindowBordersSize(nativeHandle(), &top, nullptr, nullptr, nullptr) || top <= 0) {
      return unsupported();
    }
    if (!SDL_GetWindowSize(nativeHandle(), &width, nullptr)) {
      return failed(SDL_GetError());
    }
    return WindowBounds{0, -top, width, top};
  }
#endif
  core::Result<int, Error> Window::getTitleBarHeight() const {
    auto bounds = getTitleBarBounds();
    if (!bounds) {
      return std::unexpected(bounds.error());
    }
    return bounds->height;
  }

  static SDL_HitTestResult SDLCALL hitTest(SDL_Window*,
    const SDL_Point* point,
    void* data) noexcept {
    try {
      auto& callback = *static_cast<HitTestCallback*>(data);
      if (!callback) {
        return SDL_HITTEST_NORMAL;
      }
      switch (callback({point->x, point->y})) {
        case WindowHitTest::Caption:
          return SDL_HITTEST_DRAGGABLE;
        case WindowHitTest::ResizeTop:
          return SDL_HITTEST_RESIZE_TOP;
        case WindowHitTest::ResizeBottom:
          return SDL_HITTEST_RESIZE_BOTTOM;
        case WindowHitTest::ResizeLeft:
          return SDL_HITTEST_RESIZE_LEFT;
        case WindowHitTest::ResizeRight:
          return SDL_HITTEST_RESIZE_RIGHT;
        case WindowHitTest::ResizeTopLeft:
          return SDL_HITTEST_RESIZE_TOPLEFT;
        case WindowHitTest::ResizeTopRight:
          return SDL_HITTEST_RESIZE_TOPRIGHT;
        case WindowHitTest::ResizeBottomLeft:
          return SDL_HITTEST_RESIZE_BOTTOMLEFT;
        case WindowHitTest::ResizeBottomRight:
          return SDL_HITTEST_RESIZE_BOTTOMRIGHT;
        default:
          return SDL_HITTEST_NORMAL;
      }
    } catch (...) {
      // Never unwind through the native window procedure.
      return SDL_HITTEST_NORMAL;
    }
  }

  core::Result<void, Error> Window::setHitTestCallback(HitTestCallback callback) {
    if (!supports(Capability::CustomHitTesting)) {
      return unsupported();
    }
    if (!SDL_SetWindowHitTest(nativeHandle(), callback ? hitTest : nullptr, &hitTest_)) {
      return failed(SDL_GetError());
    }
    hitTest_ = std::move(callback);
    return {};
  }
#if !defined(SDL_PLATFORM_WIN32)
  core::Result<void, Error> Window::beginSystemMove() {
    return unsupported();
  }

  core::Result<void, Error> Window::beginSystemResize(ResizeEdge) {
    return unsupported();
  }
#endif
  core::Result<void, Error> Window::showSystemMenu(Point position) {
    if (!supports(Capability::SystemMenu)) {
      return unsupported();
    }
    if (!SDL_ShowWindowSystemMenu(nativeHandle(), position.x, position.y)) {
      return failed(SDL_GetError());
    }
    return {};
  }
}  // namespace ladybyte::platform::sdl3
