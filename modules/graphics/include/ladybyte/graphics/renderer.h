#pragma once
#include <ladybyte/graphics/surface.h>

namespace ladybyte::graphics {
  // Replaces the complete opaque window frame. Presentation is separate.
  class LB_GRAPHICS_API CairoRenderer {
    public:
      [[nodiscard]] core::Result<void, Error> render(const DisplayList&,
        Surface&,
        float scale = 1,
        Color background = {255, 255, 255}) const;
  };
}  // namespace ladybyte::graphics
