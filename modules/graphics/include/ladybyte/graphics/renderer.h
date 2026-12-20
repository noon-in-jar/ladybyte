#pragma once
#include <ladybyte/graphics/surface.h>

namespace ladybyte::graphics {
  /// Main-thread software playback into an opaque window frame.
  class LB_GRAPHICS_API CairoRenderer {
    public:
      /// @param list Borrowed commands in logical coordinates.
      /// @param surface Destination associated with a live window.
      /// @param scale Finite positive multiplier for logical coordinates.
      /// @param background Frame clear color.
      /// @return Upload status. Present separately on success.
      [[nodiscard]] core::Result<void, Error> render(const DisplayList& list,
        Surface& surface,
        float scale = 1,
        Color background = {255, 255, 255}) const;
  };
}  // namespace ladybyte::graphics
