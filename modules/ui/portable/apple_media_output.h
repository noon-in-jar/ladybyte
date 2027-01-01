#pragma once

#include <ladybyte/css/media.h>

namespace ladybyte::ui::portable_detail {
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
