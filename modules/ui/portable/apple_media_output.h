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
  // Current Quartz mode evidence. Keep the whole identity/flags/dimensions
  // for the double sample, rather than merely comparing the scan bit.
  struct MacScanModeFacts {
    std::uintptr_t display{};
    std::uint32_t mode{}, flags{};
    std::size_t width{}, height{}, pixelWidth{}, pixelHeight{};
    double refresh{};
    bool active{}, usable{}, valid{}, interlaced{};
    bool operator==(const MacScanModeFacts&) const = default;
  };
  inline std::optional<css::MediaScan> macCurrentScan(std::uintptr_t expected,
      const MacScanModeFacts& before,const MacScanModeFacts& after) noexcept {
    if(!expected||before.display!=expected||before!=after||!before.active||
       !before.usable||!before.valid||!before.width||!before.height||
       !before.pixelWidth||!before.pixelHeight)return {};
    return before.interlaced?css::MediaScan::Interlace:css::MediaScan::Progressive;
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
