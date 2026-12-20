#include <ladybyte/text.h>

#include <climits>
#include <cmath>
#include <stdexcept>

#include "font_face.h"

namespace ladybyte::text {
  struct TextLayoutEngine::Fonts {
      PangoFontMap* map = pango_cairo_font_map_new();

      ~Fonts() {
        if (map) {
          g_object_unref(map);
        }
      }
  };

  TextLayoutEngine::TextLayoutEngine()
    : fonts_(std::make_shared<Fonts>()) {
    if (!fonts_->map) {
      throw std::runtime_error("No PangoCairo font map");
    }
  }

  TextLayout TextLayoutEngine::layout(std::string_view utf8,
    const FontDescriptor& font,
    float maxWidth) const {
    constexpr float scale = PANGO_SCALE;
    if (utf8.size() > INT_MAX
      || (!utf8.empty() && !g_utf8_validate(utf8.data(), utf8.size(), nullptr))
      || !(font.size > 0 && font.size < INT_MAX / scale) || !std::isfinite(maxWidth)
      || maxWidth >= INT_MAX / scale) {
      throw std::invalid_argument("Invalid UTF-8 or layout dimensions");
    }
    std::unique_ptr<PangoContext, decltype(&g_object_unref)> contextOwner(
      pango_font_map_create_context(fonts_->map),
      g_object_unref);
    auto* context = contextOwner.get();
    std::unique_ptr<PangoLayout, decltype(&g_object_unref)> layoutOwner(pango_layout_new(context),
      g_object_unref);
    auto* layout = layoutOwner.get();
    std::unique_ptr<PangoFontDescription, decltype(&pango_font_description_free)> descOwner(
      pango_font_description_new(),
      pango_font_description_free);
    auto* desc = descOwner.get();
    pango_font_description_set_family(desc, font.family.c_str());
    pango_font_description_set_absolute_size(desc, font.size * scale);
    if (font.bold) {
      pango_font_description_set_weight(desc, PANGO_WEIGHT_BOLD);
    }
    if (font.italic) {
      pango_font_description_set_style(desc, PANGO_STYLE_ITALIC);
    }
    pango_layout_set_font_description(layout, desc);
    pango_layout_set_text(layout, utf8.empty() ? "" : utf8.data(), static_cast<int>(utf8.size()));
    if (maxWidth >= 0) {
      pango_layout_set_width(layout, static_cast<int>(maxWidth * scale));
      pango_layout_set_wrap(layout, PANGO_WRAP_WORD_CHAR);
    }
    // Constrained RTL paragraphs can have a nonzero logical origin.
    PangoRectangle logical;
    pango_layout_get_extents(layout, nullptr, &logical);
    TextLayout result{{logical.width / scale, logical.height / scale}, {}};
    std::unique_ptr<PangoLayoutIter, decltype(&pango_layout_iter_free)> iterOwner(
      pango_layout_get_iter(layout),
      pango_layout_iter_free);
    auto* iter = iterOwner.get();
    do {
      auto* run = pango_layout_iter_get_run_readonly(iter);
      if (!run) {
        continue;
      }
      auto& analysis = run->item->analysis;
      if (!analysis.font) {
        throw std::runtime_error("No resolved font");
      }
      PangoRectangle bounds;
      pango_layout_iter_get_run_extents(iter, nullptr, &bounds);
      GlyphRun output{std::make_shared<FontFace>(analysis.font),
        font.size,
        {(bounds.x - logical.x) / scale,
          (pango_layout_iter_get_run_baseline(iter) - logical.y) / scale},
        {},
        bool(analysis.level & 1)};
      for (int i = 0; i < run->glyphs->num_glyphs; ++i) {
        auto& glyph = run->glyphs->glyphs[i];
        auto g = glyph.geometry;
        output.glyphs.push_back({glyph.glyph,
          {g.x_offset / scale, g.y_offset / scale},
          {g.width / scale, 0},
          static_cast<std::uint32_t>(run->item->offset + run->glyphs->log_clusters[i])});
      }
      result.runs.push_back(std::move(output));
    } while (pango_layout_iter_next_run(iter));
    return result;
  }
}  // namespace ladybyte::text
