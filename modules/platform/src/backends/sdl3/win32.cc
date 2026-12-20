#include "decoration.h"

#include <SDL3/SDL_properties.h>

#define NOMINMAX
#include <windows.h>

#include <dwmapi.h>

namespace ladybyte::platform::sdl3 {
  namespace {
    HWND hwnd(SDL_Window* window) {
      return static_cast<HWND>(SDL_GetPointerProperty(SDL_GetWindowProperties(window),
        SDL_PROP_WINDOW_WIN32_HWND_POINTER,
        nullptr));
    }

    // Windows 11 DWMWA_BORDER_COLOR, CAPTION_COLOR and TEXT_COLOR.
    // Numeric IDs keep builds with earlier Windows SDK headers working.
    constexpr DWORD borderColor = 34, captionColor = 35, textColor = 36;

    COLORREF color(const std::optional<Color>& value) {
      return value ? RGB(value->red, value->green, value->blue) : 0xffffffffu;
    }

    bool colors(HWND window, const TitleBarStyle& style) {
      const auto background = color(style.backgroundColor);
      const auto foreground = color(style.foregroundColor);
      const auto border = color(style.borderColor);
      return SUCCEEDED(DwmSetWindowAttribute(window, captionColor, &background, sizeof(background)))
        && SUCCEEDED(DwmSetWindowAttribute(window, textColor, &foreground, sizeof(foreground)))
        && SUCCEEDED(DwmSetWindowAttribute(window, borderColor, &border, sizeof(border)));
    }

    int buttonIndex(WindowButton button) {
      switch (button) {
        case WindowButton::Close:
          return 5;
        case WindowButton::Minimize:
          return 2;
        case WindowButton::Maximize:
          return 3;
        default:
          return -1;
      }
    }

    core::Result<TITLEBARINFOEX, Error> titleInfo(SDL_Window* window) {
      TITLEBARINFOEX info{};
      info.cbSize = sizeof(info);
      SendMessageW(hwnd(window), WM_GETTITLEBARINFOEX, 0, reinterpret_cast<LPARAM>(&info));
      if (IsRectEmpty(&info.rcTitleBar)) {
        return unsupported();
      }
      return info;
    }

    core::Result<WindowBounds, Error> bounds(SDL_Window* window, RECT rect) {
      POINT origin{rect.left, rect.top};
      if (!ScreenToClient(hwnd(window), &origin)) {
        return failed("Cannot map title bar to client coordinates.");
      }
      return WindowBounds{int(origin.x),
        int(origin.y),
        int(rect.right - rect.left),
        int(rect.bottom - rect.top)};
    }

    core::Result<void, Error> command(SDL_Window* window, WPARAM action) {
      ReleaseCapture();
      if (!PostMessageW(hwnd(window), WM_SYSCOMMAND, action, GetMessagePos())) {
        return failed("Cannot post window command.");
      }
      return {};
    }
  }  // namespace

  bool supportsColors(SDL_Window* window) {
    COLORREF value;
    return SUCCEEDED(DwmGetWindowAttribute(hwnd(window), captionColor, &value, sizeof(value)));
  }

  core::Result<void, Error>
  applyStyle(SDL_Window* window, const TitleBarStyle& style, const TitleBarStyle& previous) {
    if (style.transparent || !style.showTitle) {
      return unsupported();
    }
    if (colors(hwnd(window), style)) {
      return {};
    }
    if (!colors(hwnd(window), previous)) {
      return failed("DWM failed to restore title bar colors.");
    }
    return failed("DWM rejected title bar colors.");
  }

  core::Result<WindowButtonState, Error> Window::getButtonState(WindowButton button) const {
    const auto index = buttonIndex(button);
    if (index < 0 || !supports(WindowDecorationCapability::NativeButtonBounds)) {
      return unsupported();
    }
    auto info = titleInfo(nativeHandle());
    if (!info) {
      return std::unexpected(info.error());
    }
    const auto state = info->rgstate[index];
    if (state & STATE_SYSTEM_INVISIBLE) {
      return WindowButtonState::Hidden;
    }
    return (state & STATE_SYSTEM_UNAVAILABLE) ? WindowButtonState::Disabled
                                              : WindowButtonState::Enabled;
  }

  core::Result<WindowBounds, Error> Window::getButtonBounds(WindowButton button) const {
    const auto index = buttonIndex(button);
    if (index < 0 || !supports(WindowDecorationCapability::NativeButtonBounds)) {
      return unsupported();
    }
    auto info = titleInfo(nativeHandle());
    if (!info) {
      return std::unexpected(info.error());
    }
    if (info->rgstate[index] & STATE_SYSTEM_INVISIBLE) {
      return WindowBounds{};
    }
    return bounds(nativeHandle(), info->rgrect[index]);
  }

  core::Result<WindowBounds, Error> Window::getTitleBarBounds() const {
    auto mode = getDecoration();
    if (!mode) {
      return unsupported();
    }
    if (*mode == WindowDecoration::Frameless) {
      return WindowBounds{};
    }
    auto info = titleInfo(nativeHandle());
    if (!info) {
      return std::unexpected(info.error());
    }
    return bounds(nativeHandle(), info->rcTitleBar);
  }

  core::Result<void, Error> Window::beginSystemMove() {
    if (!supports(WindowDecorationCapability::SystemMove)) {
      return unsupported();
    }
    return command(nativeHandle(), SC_MOVE | HTCAPTION);
  }

  core::Result<void, Error> Window::beginSystemResize(ResizeEdge edge) {
    if (!supports(WindowDecorationCapability::SystemResize)) {
      return unsupported();
    }
    switch (edge) {
      case ResizeEdge::Top:
        return command(nativeHandle(), SC_SIZE | WMSZ_TOP);
      case ResizeEdge::Bottom:
        return command(nativeHandle(), SC_SIZE | WMSZ_BOTTOM);
      case ResizeEdge::Left:
        return command(nativeHandle(), SC_SIZE | WMSZ_LEFT);
      case ResizeEdge::Right:
        return command(nativeHandle(), SC_SIZE | WMSZ_RIGHT);
      case ResizeEdge::TopLeft:
        return command(nativeHandle(), SC_SIZE | WMSZ_TOPLEFT);
      case ResizeEdge::TopRight:
        return command(nativeHandle(), SC_SIZE | WMSZ_TOPRIGHT);
      case ResizeEdge::BottomLeft:
        return command(nativeHandle(), SC_SIZE | WMSZ_BOTTOMLEFT);
      case ResizeEdge::BottomRight:
        return command(nativeHandle(), SC_SIZE | WMSZ_BOTTOMRIGHT);
    }
    return unsupported();
  }
}  // namespace ladybyte::platform::sdl3
