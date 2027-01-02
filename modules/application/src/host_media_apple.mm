#include "host_output.h"
#include "host_display_mode.h"

#import <TargetConditionals.h>
#if TARGET_OS_IPHONE
#import <UIKit/UIKit.h>
#else
#import <AppKit/AppKit.h>
#endif
#include "../../ui/portable/apple_media_input_native.h"
#include "../../ui/portable/apple_media_accessibility_native.h"
#include "../../ui/portable/apple_media_data_native.h"
#if TARGET_OS_OSX || TARGET_OS_IOS
#include "../../ui/portable/apple_media_output_native.h"
#include "../../ui/portable/apple_media_presentation_native.h"
#endif

namespace ladybyte::application::detail {
  std::optional<bool> readNativeReducedMotion() noexcept {
#if TARGET_OS_IPHONE
    return bool(UIAccessibilityIsReduceMotionEnabled());
#else
    if (@available(macOS 10.12, *))
      return bool(NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion);
    return {};
#endif
  }
  css::MediaInputCapabilities readNativeInputCapabilities() noexcept {
#if TARGET_OS_IPHONE
    // SDL 3.2 only registers its indirect mouse devices when the host
    // app has already enabled indirect input in its Info.plist.
    const bool indirect=[[[NSBundle mainBundle]
      objectForInfoDictionaryKey:@"UIApplicationSupportsIndirectInputEvents"] boolValue];
    return ui::portable_detail::readUIKitInputCapabilities(indirect);
#else
    return ui::portable_detail::readMacInputCapabilities();
#endif
  }
  css::MediaAccessibilityPreferences readNativeAccessibilityPreferences() noexcept {
    return ui::portable_detail::readAppleAccessibilityPreferences();
  }
#if TARGET_OS_OSX
  namespace {
    NSWindow* cocoaWindow(SDL_Window* window) noexcept {
      if(!window||!NSThread.isMainThread)return nil;
      return (__bridge NSWindow*)SDL_GetPointerProperty(SDL_GetWindowProperties(window),
        SDL_PROP_WINDOW_COCOA_WINDOW_POINTER,nullptr);
    }
  }
  OutputIdentity macOutputIdentity(SDL_Window* window) noexcept {
    return ui::portable_detail::macScreenIdentity(cocoaWindow(window));
  }
  css::MediaOutputCapabilities readMacOutputCapabilities(SDL_Window* window,OutputIdentity key) noexcept {
    return ui::portable_detail::readMacScreenOutput(cocoaWindow(window),key);
  }
#elif TARGET_OS_IOS
  namespace {
    UIWindow* uiKitWindow(SDL_Window* window) noexcept {
      if(!window||!NSThread.isMainThread)return nil;
      return (__bridge UIWindow*)SDL_GetPointerProperty(SDL_GetWindowProperties(window),
        SDL_PROP_WINDOW_UIKIT_WINDOW_POINTER,nullptr);
    }
  }
  std::optional<css::MediaDisplayMode> readUIKitWindowDisplayMode(SDL_Window* window) noexcept {
    auto* native=uiKitWindow(window);
    if(!native)return {};
    const auto flags=SDL_GetWindowFlags(window);
    if(flags&(SDL_WINDOW_HIDDEN|SDL_WINDOW_MINIMIZED|SDL_WINDOW_EXTERNAL|
             SDL_WINDOW_TOOLTIP|SDL_WINDOW_POPUP_MENU))return {};
    // SDL UIKit's fullscreen/borderless flags control status bar styling,
    // not verified full-display presentation.
    return ui::portable_detail::readUIKitDisplayMode(native,
      bool(flags&(SDL_WINDOW_FULLSCREEN|SDL_WINDOW_BORDERLESS)));
  }
  std::optional<bool> readUIKitWindowInversion(SDL_Window* window) noexcept {
    return ui::portable_detail::readUIKitInvertedColors(uiKitWindow(window));
  }
  OutputIdentity uiKitOutputIdentity(SDL_Window* window) noexcept {
    return ui::portable_detail::uiKitScreenIdentity(uiKitWindow(window));
  }
  css::MediaOutputCapabilities readUIKitOutputCapabilities(SDL_Window* window,OutputIdentity key) noexcept {
    return ui::portable_detail::readUIKitScreenOutput(uiKitWindow(window),key);
  }
#endif
#if TARGET_OS_OSX || TARGET_OS_IOS
  namespace { ui::portable_detail::AppleReducedDataObservation dataObservation; }
  std::optional<bool> readNativeReducedData() noexcept {
    try {
      dataObservation.start();
      return dataObservation.preference();
    } catch(...) {return {};}
  }
  void resetNativeHostMedia() noexcept {dataObservation.stop();}
#else
  std::optional<bool> readNativeReducedData() noexcept {return {};}
  void resetNativeHostMedia() noexcept {}
#endif
}
