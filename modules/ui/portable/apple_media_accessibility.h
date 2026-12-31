#pragma once

#include <ladybyte/css/media.h>

namespace ladybyte::ui::portable_detail {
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
