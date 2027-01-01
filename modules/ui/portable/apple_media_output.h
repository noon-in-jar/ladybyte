#pragma once

#include <ladybyte/css/media.h>

namespace ladybyte::ui::portable_detail {
  // Display gamut is independent of sample precision, and ordinary
  // visual output establishes standard range without establishing HDR.
  inline css::MediaColorCapabilities appleScreenColor(bool associated,
      std::optional<bool> srgb={},std::optional<bool> p3={}) noexcept {
    if(!associated)return {};
    return {.srgb=srgb,.p3=p3,.standardRange=true};
  }
  enum class AppleDisplayGamut { Unknown, SRGB, P3 };
  inline css::MediaOutputCapabilities appleUIKitScreenOutput(bool associated,
      AppleDisplayGamut gamut) noexcept {
    if(!associated)return {};
    css::MediaOutputCapabilities result;
    switch(gamut) {
      case AppleDisplayGamut::SRGB:result.visual=appleScreenColor(true,true,false);break;
      case AppleDisplayGamut::P3:result.visual=appleScreenColor(true,true,true);break;
      default:result.visual=appleScreenColor(true);break;
    }
    return result;
  }
  enum class AppleScreenDepthModel { Unknown, DirectRGB, DirectGray };
  // Only documented current screen depth, never a window backing store,
  // color profile gamut, supported maximum depth, or GPU texture format.
  struct AppleScreenDepthFacts {
    AppleScreenDepthModel model{};
    std::int64_t sampleBits{}, pixelBits{};
    bool planar{};
    css::MediaOutputCapabilities capabilities() const noexcept {
      if(planar||sampleBits<=0||pixelBits<=0||sampleBits>UINT32_MAX)return {};
      switch(model) {
        case AppleScreenDepthModel::DirectRGB:
          if(sampleBits>pixelBits/3)return {};
          return {std::uint32_t(sampleBits),0,0};
        case AppleScreenDepthModel::DirectGray:
          if(sampleBits>pixelBits)return {};
          return {0,std::uint32_t(sampleBits),0};
        default:return {};
      }
    }
  };
}
