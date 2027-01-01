#pragma once
#import <TargetConditionals.h>
#if TARGET_OS_OSX
#import <AppKit/AppKit.h>
#elif TARGET_OS_IOS
#import <UIKit/UIKit.h>
#endif
#include "apple_media_presentation.h"

namespace ladybyte::ui::portable_detail {
#if TARGET_OS_OSX
  inline std::optional<css::MediaDisplayMode> readMacDisplayMode(NSWindow* window) noexcept {
    if(!NSThread.isMainThread||!window)return {};
    return MacPresentationFacts{bool(window.screen&&window.contentView),bool(window.isVisible&&!NSApp.isHidden),
      bool(window.isMiniaturized),bool(window.styleMask&NSWindowStyleMaskFullScreen)}.mode();
  }
#elif TARGET_OS_IOS
  inline std::optional<css::MediaDisplayMode> readUIKitDisplayMode(UIWindow* window,
      bool ambiguousFullscreenRequest=false) noexcept {
    if(!NSThread.isMainThread||!window)return {};
    UIWindowScene* scene=window.windowScene;
    if(!scene||!scene.screen||![scene.windows containsObject:window])return {};
    AppleScenePresentation presentation=AppleScenePresentation::Unknown;
    switch(scene.activationState) {
      case UISceneActivationStateForegroundActive:presentation=AppleScenePresentation::ForegroundActive;break;
      case UISceneActivationStateForegroundInactive:presentation=AppleScenePresentation::ForegroundInactive;break;
      case UISceneActivationStateBackground:presentation=AppleScenePresentation::Background;break;
      case UISceneActivationStateUnattached:presentation=AppleScenePresentation::Unattached;break;
      default:break;
    }
    return UIKitPresentationFacts{true,!window.isHidden,window.rootViewController!=nil,
      presentation,ambiguousFullscreenRequest}.mode();
  }
#endif
}
