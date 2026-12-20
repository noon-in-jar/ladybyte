#pragma once
#include <pango/pangocairo.h>

namespace ladybyte::text {
  // Keep the exact fallback font (including face index and variations) alive.
  struct FontFace {
      explicit FontFace(PangoFont* resolved)
        : font(resolved) {
        g_object_ref(font);
      }

      ~FontFace() {
        g_object_unref(font);
      }

      FontFace(const FontFace&) = delete;
      FontFace& operator=(const FontFace&) = delete;
      PangoFont* font;
  };
}  // namespace ladybyte::text
