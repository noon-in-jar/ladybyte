#pragma once
#import <TargetConditionals.h>
#if TARGET_OS_OSX
#import <AppKit/AppKit.h>
#import <CoreGraphics/CoreGraphics.h>
#import <IOKit/graphics/IOGraphicsTypes.h>
#elif TARGET_OS_IOS
#import <UIKit/UIKit.h>
#endif
#include "apple_media_output.h"

namespace ladybyte::ui::portable_detail {
#if TARGET_OS_OSX
  inline std::uintptr_t macScreenIdentity(NSWindow* window) noexcept {
    if(!NSThread.isMainThread||!window)return 0;
    NSScreen* screen=window.screen;
    NSNumber* number=screen.deviceDescription[@"NSScreenNumber"];
    if(![number isKindOfClass:NSNumber.class])return 0;
    return number.unsignedIntValue;
  }

  inline MacScanModeFacts readMacScanMode(NSWindow* window,
      std::uintptr_t expected) noexcept {
    const auto associated=[&]{return expected&&macScreenIdentity(window)==expected&&
      window.contentView&&window.isVisible&&!window.isMiniaturized&&!NSApp.isHidden;};
    if(!associated())return {};
    const auto display=static_cast<CGDirectDisplayID>(expected);
    // No physical output ordering can be attributed to a sleeping or
    // ambiguous mirror set. Never substitute the main display.
    const auto active=[&]{return CGDisplayIsOnline(display)&&CGDisplayIsActive(display)&&
      !CGDisplayIsAsleep(display)&&!CGDisplayIsInMirrorSet(display);};
    if(!active())return {};
    CGDisplayModeRef mode=CGDisplayCopyDisplayMode(display);
    if(!mode)return {};
    const auto flags=CGDisplayModeGetIOFlags(mode);
    MacScanModeFacts facts{expected,static_cast<std::uint32_t>(CGDisplayModeGetIODisplayModeID(mode)),flags,
      CGDisplayModeGetWidth(mode),CGDisplayModeGetHeight(mode),
      CGDisplayModeGetPixelWidth(mode),CGDisplayModeGetPixelHeight(mode),
      CGDisplayModeGetRefreshRate(mode),true,bool(CGDisplayModeIsUsableForDesktopGUI(mode)),
      bool(flags&kDisplayModeValidFlag),bool(flags&kDisplayModeInterlacedFlag)};
    CGDisplayModeRelease(mode);
    if(!active()||!associated())return {};
    return facts;
  }

  inline css::MediaOutputCapabilities readMacScreenOutput(NSWindow* window,
      std::uintptr_t expected) noexcept {
    if(!expected||macScreenIdentity(window)!=expected)return {};
    NSScreen* screen=window.screen;
    if(!screen)return {};
    const auto scanBefore=readMacScanMode(window,expected);
    const auto depth=screen.depth;
    auto visual=appleScreenColor(true);
    if(@available(macOS 10.12,*)) {
      visual=appleScreenColor(true,bool([screen canRepresentDisplayGamut:NSDisplayGamutSRGB]),
        bool([screen canRepresentDisplayGamut:NSDisplayGamutP3]));
    }
    if(macScreenIdentity(window)!=expected||window.screen!=screen)return {};
    NSString* space=depth?NSColorSpaceFromDepth(depth):nil;
    AppleScreenDepthModel model=AppleScreenDepthModel::Unknown;
    if([space isEqualToString:NSCalibratedRGBColorSpace]||
       [space isEqualToString:NSDeviceRGBColorSpace])
      model=AppleScreenDepthModel::DirectRGB;
    else if([space isEqualToString:NSCalibratedWhiteColorSpace]||
            [space isEqualToString:NSDeviceWhiteColorSpace]||
            [space isEqualToString:NSCalibratedBlackColorSpace]||
            [space isEqualToString:NSDeviceBlackColorSpace])
      model=AppleScreenDepthModel::DirectGray;
    // Depth is a system-reported screen format, not a physical panel or
    // wire-depth measurement. Do not derive palette entries from bit count.
    const auto facts=depth?AppleScreenDepthFacts{model,NSBitsPerSampleFromDepth(depth),
      NSBitsPerPixelFromDepth(depth),bool(NSPlanarFromDepth(depth))}:AppleScreenDepthFacts{};
    if(macScreenIdentity(window)!=expected||window.screen!=screen)return {};
    auto result=window.screen.depth==depth?facts.capabilities():css::MediaOutputCapabilities{};
    result.visual=visual;
    const auto scanAfter=readMacScanMode(window,expected);
    if(macScreenIdentity(window)!=expected||window.screen!=screen)return {};
    result.scan=macCurrentScan(expected,scanBefore,scanAfter);
    return result;
  }
#elif TARGET_OS_IOS
  inline std::uintptr_t uiKitScreenIdentity(UIWindow* window) noexcept {
    if(!NSThread.isMainThread||!window)return 0;
    // A scene-less window has no trustworthy associated screen. Never
    // substitute the primary display or a view/window trait override.
    return reinterpret_cast<std::uintptr_t>((__bridge void*)window.windowScene.screen);
  }

  inline css::MediaOutputCapabilities readUIKitScreenOutput(UIWindow* window,
      std::uintptr_t expected) noexcept {
    if(!expected||uiKitScreenIdentity(window)!=expected)return {};
    UIScreen* screen=window.windowScene.screen;
    if(!screen)return {};
    const auto value=screen.traitCollection.displayGamut;
    auto gamut=AppleDisplayGamut::Unknown;
    if(value==UIDisplayGamutSRGB)gamut=AppleDisplayGamut::SRGB;
    else if(value==UIDisplayGamutP3)gamut=AppleDisplayGamut::P3;
    if(uiKitScreenIdentity(window)!=expected||window.windowScene.screen!=screen||
       screen.traitCollection.displayGamut!=value)return {};
    return appleUIKitScreenOutput(true,gamut);
  }
#endif
}
