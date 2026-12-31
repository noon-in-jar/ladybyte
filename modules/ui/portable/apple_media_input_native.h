#pragma once

#include "apple_media_input.h"
#import <TargetConditionals.h>

#if TARGET_OS_IPHONE
#import <UIKit/UIKit.h>
#import <GameController/GameController.h>

namespace ladybyte::ui::portable_detail {
  inline css::MediaInputCapabilities readUIKitInputCapabilities(bool indirectPointerEnabled=true) {
    // All callers sample on the native UI/SDL main thread.
    if(!NSThread.isMainThread)return {};
#if TARGET_OS_MACCATALYST
    return {};
#else
    // iOS apps can run on a Mac with phone/pad idiom. Do not invent a
    // touch device or classify a possibly emulated Mac mouse as physical.
    if(@available(iOS 14.0,*)) {
      if([NSProcessInfo.processInfo isiOSAppOnMac])return {};
    }
    const auto idiom=UIDevice.currentDevice.userInterfaceIdiom;
    if(idiom!=UIUserInterfaceIdiomPhone&&idiom!=UIUserInterfaceIdiomPad)
      return {};
    bool mouse=false;
    if(@available(iOS 14.0,*)) {
      if(indirectPointerEnabled)mouse=[GCMouse mice].count!=0;
    }
    return uiKitInputCapabilities(UIKitInputHost::Touch,mouse);
#endif
  }
}
#endif
