#pragma once

#include <ladybyte/css/media.h>

namespace ladybyte::ui::portable_detail {
  // A setting describes an observed full-output effect only on an
  // associated supported primary presentation. Content-aware or generic
  // inversion flags cannot establish Classic Invert.
  inline std::optional<bool> fullOutputInversion(bool associated,
      std::optional<bool> classicInvert) noexcept {
    return associated?classicInvert:std::nullopt;
  }

  // Apple exposes Increase Contrast and Reduce Transparency as independent
  // system preferences. Neither implies that the renderer forces a palette.
  inline css::MediaAccessibilityPreferences appleAccessibilityPreferences(
      std::optional<bool> increaseContrast,std::optional<bool> reduceTransparency) {
    css::MediaAccessibilityPreferences result;
    if(increaseContrast)result.contrast=*increaseContrast?
      css::MediaContrast::More:css::MediaContrast::NoPreference;
    result.reducedTransparency=reduceTransparency;
    return result;
  }
}
