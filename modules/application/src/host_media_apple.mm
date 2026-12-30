#include "host_media.h"

#import <TargetConditionals.h>
#if TARGET_OS_IPHONE
#import <UIKit/UIKit.h>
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
  void resetNativeHostMedia() noexcept {}
}
