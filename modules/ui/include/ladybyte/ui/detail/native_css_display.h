#pragma once

#include <ladybyte/css/media.h>

namespace ladybyte::ui::detail {
  // The owned SDL/Cairo and AppKit/UIKit pipelines render spatially
  // positioned, independently sized glyphs and graphics, not a terminal
  // with fixed character cells. This is verified for the UA presentation
  // pipeline; it does not identify a monitor's physical scanning process.
  // Arbitrary embedded Context/StyleTree instances retain unknown facts.
  constexpr css::MediaDisplayCharacteristics nativeBitmapDisplayCharacteristics() noexcept {
    return {.grid=false};
  }
}
