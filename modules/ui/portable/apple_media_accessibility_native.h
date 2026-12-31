#pragma once

#include "apple_media_accessibility.h"
#import <TargetConditionals.h>
#if TARGET_OS_IPHONE
#import <UIKit/UIKit.h>
#else
#import <AppKit/AppKit.h>
#endif

namespace ladybyte::ui::portable_detail {
  inline css::MediaAccessibilityPreferences readAppleAccessibilityPreferences() {
    if(!NSThread.isMainThread)return {};
#if TARGET_OS_IPHONE
    // Public system accessibility preferences; independent of the app's
    // chosen theme and the trait override on individual UIKit controls.
    return appleAccessibilityPreferences(bool(UIAccessibilityDarkerSystemColorsEnabled()),
      bool(UIAccessibilityIsReduceTransparencyEnabled()));
#else
    if(@available(macOS 10.10,*)) {
      auto* workspace=NSWorkspace.sharedWorkspace;
      if(workspace)return appleAccessibilityPreferences(
        bool(workspace.accessibilityDisplayShouldIncreaseContrast),
        bool(workspace.accessibilityDisplayShouldReduceTransparency));
    }
    return {};
#endif
  }
}
