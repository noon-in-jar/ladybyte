#pragma once
#include <ladybyte/core/geometry.h>
#include <ladybyte/core/math/types.h>
#include <ladybyte/text/export.h>

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace ladybyte::text {
  struct FontDescriptor {
      std::string family = "Sans";
      float size = 14;
      bool bold{}, italic{};
  };
  struct FontFace;

  struct PositionedGlyph {
      std::uint32_t id;
      math::Vec2 offset{}, advance{};
      std::uint32_t cluster;  // Absolute UTF-8 byte offset, in visual glyph order.
  };

  struct GlyphRun {
      std::shared_ptr<const FontFace> font;
      float fontSize;
      math::Vec2 origin{};  // Baseline relative to layout top left.
      std::vector<PositionedGlyph> glyphs;
      bool rightToLeft;
  };

  struct TextLayout {
      core::Size<float> size{};
      std::vector<GlyphRun> runs;
  };

  class LB_TEXT_API TextLayoutEngine {
    public:
      TextLayoutEngine();
      TextLayout
      layout(std::string_view utf8, const FontDescriptor& font = {}, float maxWidth = -1) const;

    private:
      struct Fonts;
      std::shared_ptr<Fonts> fonts_;
  };
}  // namespace ladybyte::text
