#pragma once
#include <cstdint>

namespace ladybyte::graphics {
  /// Straight alpha and sRGB channels in the range 0 to 255.
  struct Color {
      std::uint8_t red{}, green{}, blue{}, alpha = 255;
      bool operator==(const Color&) const = default;
  };
}
