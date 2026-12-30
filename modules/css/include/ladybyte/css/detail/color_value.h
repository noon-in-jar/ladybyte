#pragma once
#include <array>
#include <cstdint>
#include <optional>

namespace ladybyte::css::detail {
  // Renderer-independent computed color. Keep authored coordinates and
  // missingness intact; project a separate paint value only when needed.
  enum class FunctionalColorSpace { Srgb, Hsl, Hwb, Lab, Lch, Oklab, Oklch,
    SrgbLinear, DisplayP3, DisplayP3Linear, A98Rgb, ProPhotoRgb, Rec2020, XyzD50, XyzD65 };
  struct FunctionalColor {
    FunctionalColorSpace space;
    std::array<std::optional<double>,3> channels; // RGB/XYZ reference [0,1]; HSL/HWB hue degrees and fractions; Lab/OKLab native coordinate scales
    std::optional<double> alpha=1.;
    bool legacy{};
    bool explicitColor{}; // color() syntax, including its non-clamped sRGB form
    bool operator==(const FunctionalColor&) const = default;
  };

  inline FunctionalColor srgbColorValue(std::uint8_t r,std::uint8_t g,std::uint8_t b,std::uint8_t a=255) {
    return {FunctionalColorSpace::Srgb,{r/255.,g/255.,b/255.},a/255.};
  }
}
