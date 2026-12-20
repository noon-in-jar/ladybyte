#include <SDL3/SDL_properties.h>

#import <AppKit/AppKit.h>
#include <cmath>

#include "decoration.h"

namespace ladybyte::platform::sdl3 {
  namespace {
    // SDL owns both the NSWindow and its standard controls.
    NSWindow* cocoa(SDL_Window* window) {
      return (__bridge NSWindow*)SDL_GetPointerProperty(SDL_GetWindowProperties(window),
        SDL_PROP_WINDOW_COCOA_WINDOW_POINTER,
        nullptr);
    }

    NSButton* control(SDL_Window* window, WindowButton button) {
      auto* native = cocoa(window);
      switch (button) {
        case WindowButton::Close:
          return [native standardWindowButton:NSWindowCloseButton];
        case WindowButton::Minimize:
          return [native standardWindowButton:NSWindowMiniaturizeButton];
        case WindowButton::Maximize:
          return [native standardWindowButton:NSWindowZoomButton];
        // AppKit shares the green control between zoom and fullscreen.
        default:
          return nil;
      }
    }

    WindowBounds bounds(NSWindow* window, NSRect rect) {
      auto* view = window.contentView;
      NSRect local = [view convertRect:rect fromView:nil];
      CGFloat y = view.isFlipped ? NSMinY(local) : NSMaxY(view.bounds) - NSMaxY(local);
      return {int(std::round(NSMinX(local))),
        int(std::round(y)),
        int(std::round(NSWidth(local))),
        int(std::round(NSHeight(local)))};
    }
  }  // namespace

  bool extended(SDL_Window* window) {
    return (cocoa(window).styleMask & NSWindowStyleMaskFullSizeContentView) != 0;
  }

  void setExtended(SDL_Window* window, bool enabled) {
    auto* native = cocoa(window);
    if (enabled) {
      native.styleMask |= NSWindowStyleMaskFullSizeContentView;
    } else {
      native.styleMask &= ~NSWindowStyleMaskFullSizeContentView;
    }
  }

  core::Result<void, Error>
  applyStyle(SDL_Window* window, const TitleBarStyle& style, const TitleBarStyle&) {
    if (style.backgroundColor || style.foregroundColor || style.borderColor) {
      return unsupported();
    }
    auto* native = cocoa(window);
    native.titleVisibility = style.showTitle ? NSWindowTitleVisible : NSWindowTitleHidden;
    native.titlebarAppearsTransparent = style.transparent;
    return {};
  }

  core::Result<WindowButtonState, Error> Window::getButtonState(WindowButton button) const {
    if (!supports(WindowDecorationCapability::NativeButtonState)) {
      return unsupported();
    }
    auto* item = control(nativeHandle(), button);
    if (!item) {
      return unsupported();
    }
    if (item.hidden) {
      return WindowButtonState::Hidden;
    }
    return item.enabled ? WindowButtonState::Enabled : WindowButtonState::Disabled;
  }

  core::Result<void, Error>
  applyButton(SDL_Window* window, WindowButton button, WindowButtonState state) {
    auto* item = control(window, button);
    if (!item) {
      return unsupported();
    }
    item.hidden = state == WindowButtonState::Hidden;
    if (!item.hidden) {
      item.enabled = state == WindowButtonState::Enabled;
    }
    return {};
  }

  core::Result<WindowBounds, Error> Window::getButtonBounds(WindowButton button) const {
    auto state = getButtonState(button);
    if (!state) {
      return std::unexpected(state.error());
    }
    if (*state == WindowButtonState::Hidden) {
      return WindowBounds{};
    }
    auto* item = control(nativeHandle(), button);
    return bounds(cocoa(nativeHandle()), [item convertRect:item.bounds toView:nil]);
  }

  core::Result<WindowBounds, Error> Window::getTitleBarBounds() const {
    auto mode = getDecoration();
    if (!mode) {
      return unsupported();
    }
    if (*mode == WindowDecoration::Frameless) {
      return WindowBounds{};
    }
    auto* native = cocoa(nativeHandle());
    const auto frame = native.frame;
    const auto height = NSHeight(frame) - NSMaxY(native.contentLayoutRect);
    return bounds(native, NSMakeRect(0, NSHeight(frame) - height, NSWidth(frame), height));
  }
}  // namespace ladybyte::platform::sdl3
