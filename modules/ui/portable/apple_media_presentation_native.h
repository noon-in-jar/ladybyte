#pragma once
#import <TargetConditionals.h>
#if TARGET_OS_OSX
#import <AppKit/AppKit.h>
#elif TARGET_OS_IOS
#import <UIKit/UIKit.h>
#endif
#include "apple_media_presentation.h"
#include "apple_media_accessibility.h"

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
  inline std::optional<bool> readUIKitInvertedColors(UIWindow* window) noexcept {
    if(!readUIKitDisplayMode(window))return {};
#if TARGET_OS_MACCATALYST
    return {};
#else
    if([NSProcessInfo.processInfo isiOSAppOnMac])return {};
    const auto idiom=UIDevice.currentDevice.userInterfaceIdiom;
    if(idiom!=UIUserInterfaceIdiomPhone&&idiom!=UIUserInterfaceIdiomPad)return {};
    // The documented Classic Invert preference, not Smart Invert. Limit
    // the global setting to the actual primary device screen.
    if(window.windowScene.screen!=UIScreen.mainScreen)return {};
    return fullOutputInversion(true,bool(UIAccessibilityIsInvertColorsEnabled()));
#endif
  }
#endif
}
