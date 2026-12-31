#include "host_media.h"

#import <TargetConditionals.h>
#if TARGET_OS_IPHONE
#import <UIKit/UIKit.h>
#include "../../ui/portable/apple_media_input_native.h"
#else
#import <AppKit/AppKit.h>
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
    // Native Mac cursor/touch enumeration is the next separate stage.
    return {};
#endif
  }
  void resetNativeHostMedia() noexcept {}
}
