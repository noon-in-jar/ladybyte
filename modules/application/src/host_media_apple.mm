#include "host_output.h"

#import <TargetConditionals.h>
#if TARGET_OS_IPHONE
#import <UIKit/UIKit.h>
#else
#import <AppKit/AppKit.h>
#endif
#include "../../ui/portable/apple_media_input_native.h"
#include "../../ui/portable/apple_media_accessibility_native.h"
#if TARGET_OS_OSX || TARGET_OS_IOS
#include "../../ui/portable/apple_media_output_native.h"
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
  OutputIdentity uiKitOutputIdentity(SDL_Window* window) noexcept {
    return ui::portable_detail::uiKitScreenIdentity(uiKitWindow(window));
  }
  css::MediaOutputCapabilities readUIKitOutputCapabilities(SDL_Window* window,OutputIdentity key) noexcept {
    return ui::portable_detail::readUIKitScreenOutput(uiKitWindow(window),key);
  }
#endif
  void resetNativeHostMedia() noexcept {}
}
