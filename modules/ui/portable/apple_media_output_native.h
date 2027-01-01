#pragma once
#import <AppKit/AppKit.h>
#include "apple_media_output.h"

namespace ladybyte::ui::portable_detail {
  inline std::uintptr_t macScreenIdentity(NSWindow* window) noexcept {
    if(!NSThread.isMainThread||!window)return 0;
    NSScreen* screen=window.screen;
    NSNumber* number=screen.deviceDescription[@"NSScreenNumber"];
    if(![number isKindOfClass:NSNumber.class])return 0;
    return number.unsignedIntValue;
  }

  inline css::MediaOutputCapabilities readMacScreenOutput(NSWindow* window,
      std::uintptr_t expected) noexcept {
    if(!expected||macScreenIdentity(window)!=expected)return {};
    NSScreen* screen=window.screen;
    const auto depth=screen.depth;
    if(!screen||depth==0)return {};
    NSString* space=NSColorSpaceFromDepth(depth);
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
    const AppleScreenDepthFacts facts{model,NSBitsPerSampleFromDepth(depth),
      NSBitsPerPixelFromDepth(depth),bool(NSPlanarFromDepth(depth))};
    if(macScreenIdentity(window)!=expected||window.screen.depth!=depth)return {};
    return facts.capabilities();
  }
}
