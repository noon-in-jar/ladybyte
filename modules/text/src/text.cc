#include <ladybyte/text.h>

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstring>
#include <stdexcept>

#ifdef __APPLE__
#include <cstdlib>
#endif

#include "font_face.h"

#ifdef __ANDROID__
#include <fontconfig/fontconfig.h>
#include <pango/pangofc-fontmap.h>
#endif

namespace ladybyte::text {
#ifdef __ANDROID__
  namespace {
    PangoFontMap* createFontMap() {
      // Android has system fonts but no desktop /etc/fonts configuration.
      // Set up a private font map so host build paths and environment variables
      // cannot determine the fonts of an APK.
      std::unique_ptr<FcConfig, decltype(&FcConfigDestroy)> config(FcConfigCreate(), FcConfigDestroy);
      constexpr auto xml = R"(<?xml version="1.0"?>
<fontconfig>
  <dir>/system/fonts</dir>
  <dir>/product/fonts</dir>
  <alias><family>sans-serif</family><prefer><family>Roboto</family><family>Noto Sans</family></prefer></alias>
  <alias><family>serif</family><prefer><family>Noto Serif</family></prefer></alias>
  <alias><family>monospace</family><prefer><family>Roboto Mono</family><family>Droid Sans Mono</family></prefer></alias>
</fontconfig>)";
      if (!config || !FcConfigParseAndLoadFromMemory(config.get(),
            reinterpret_cast<const FcChar8*>(xml), FcTrue)
          || !FcConfigBuildFonts(config.get())) {
        throw std::runtime_error("Unable to initialize Android system fonts");
      }
      auto* map = pango_cairo_font_map_new_for_font_type(CAIRO_FONT_TYPE_FT);
      if (!map) {
        throw std::runtime_error("Android requires PangoCairo's Fontconfig backend");
      }
      pango_fc_font_map_set_config(PANGO_FC_FONT_MAP(map), config.get());
      return map;
    }
  }  // namespace
#elif defined(__APPLE__)
  namespace {
    PangoFontMap* createFontMap() {
      // CoreText font maps do not implement pango_font_map_add_font_file().
      // Select Fontconfig before creating the map so packaged fonts can be added.
      if (!std::getenv("PANGOCAIRO_BACKEND")) {
        setenv("PANGOCAIRO_BACKEND", "fc", 0);
      }
      return pango_cairo_font_map_new();
    }
  }  // namespace
#endif

  struct TextLayout::Positions {
      std::shared_ptr<PangoLayout> layout;
      PangoRectangle origin;

      int checked(std::size_t offset) const {
        auto* text = pango_layout_get_text(layout.get());
        if (offset > std::strlen(text) || (text[offset] & 0xc0) == 0x80) {
          throw std::invalid_argument("Invalid UTF-8 offset");
        }
        return static_cast<int>(offset);
      }

      std::size_t resolve(int index, int trailing) const {
        auto* text = pango_layout_get_text(layout.get());
        if (index < 0) {
          return 0;
        }
        if (index == G_MAXINT) {
          return std::strlen(text);
        }
        return g_utf8_offset_to_pointer(text + index, trailing) - text;
      }
  };

  core::Rect<float> TextLayout::cursor(std::size_t offset) const {
    if (!positions) {
      return {};
    }
    PangoRectangle strong;
    pango_layout_get_cursor_pos(positions->layout.get(),
      positions->checked(offset),
      &strong,
      nullptr);
    constexpr float scale = PANGO_SCALE;
    return {(strong.x - positions->origin.x) / scale,
      (strong.y - positions->origin.y) / scale,
      1,
      strong.height / scale};
  }

  std::size_t TextLayout::hitTest(math::Vec2 point) const {
    if (!positions) {
      return 0;
    }
    auto units = [](float v, int origin) {
      if (!std::isfinite(v)) {
        throw std::invalid_argument("Invalid hit point");
      }
      return static_cast<int>(
        std::clamp(double(v) * PANGO_SCALE + origin, double(INT_MIN), double(INT_MAX)));
    };
    int index, trailing;
    pango_layout_xy_to_index(positions->layout.get(),
      units(point.x, positions->origin.x),
      units(point.y, positions->origin.y),
      &index,
      &trailing);
    return positions->resolve(index, trailing);
  }

  std::size_t TextLayout::visual(std::size_t offset, bool right) const {
    if (!positions) {
      return 0;
    }
    int index, trailing;
    pango_layout_move_cursor_visually(positions->layout.get(),
      true,
      positions->checked(offset),
      0,
      right ? 1 : -1,
      &index,
      &trailing);
    if (index < 0 || index == G_MAXINT) {
      return offset;
    }
    return positions->resolve(index, trailing);
  }

  std::vector<core::Rect<float>> TextLayout::selection(std::size_t a, std::size_t b) const {
    std::vector<core::Rect<float>> result;
    if (!positions || a == b) {
      return result;
    }
    int start = positions->checked(std::min(a, b)), end = positions->checked(std::max(a, b));
    constexpr float scale = PANGO_SCALE;
    std::unique_ptr<PangoLayoutIter, decltype(&pango_layout_iter_free)> iter(
      pango_layout_get_iter(positions->layout.get()),
      pango_layout_iter_free);
    do {
      auto* line = pango_layout_iter_get_line_readonly(iter.get());
      int* ranges;
      int count;
      pango_layout_line_get_x_ranges(line, start, end, &ranges, &count);
      std::unique_ptr<int, decltype(&g_free)> owner(ranges, g_free);
      PangoRectangle box;
      pango_layout_iter_get_line_extents(iter.get(), nullptr, &box);
      for (int i = 0; i < 2 * count; i += 2) {
        result.push_back({(ranges[i] - positions->origin.x) / scale,
          (box.y - positions->origin.y) / scale,
          (ranges[i + 1] - ranges[i]) / scale,
          box.height / scale});
      }
    } while (pango_layout_iter_next_line(iter.get()));
    return result;
  }

  struct TextLayoutEngine::Fonts {
#if defined(__APPLE__) || defined(__ANDROID__)
      PangoFontMap* map = createFontMap();
#else
      PangoFontMap* map = pango_cairo_font_map_new();
#endif

      std::vector<std::shared_ptr<const std::filesystem::path>> files;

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

  unsigned TextLayoutEngine::fontMapSerial() const {
    return pango_font_map_get_serial(fonts_->map);
  }

  void TextLayoutEngine::registerFont(std::shared_ptr<const std::filesystem::path> file) {
#if PANGO_VERSION_CHECK(1, 56, 0)
    if (!file) {
      throw std::invalid_argument("Missing font file");
    }
    for (auto& registered : fonts_->files) {
      if (*registered == *file) {
        return;
      }
    }
    GError* error = nullptr;
    if (!pango_font_map_add_font_file(fonts_->map, file->string().c_str(), &error)) {
      std::string message = error ? error->message : "Font registration failed";
      g_clear_error(&error);
      throw std::runtime_error(message);
    }
    fonts_->files.push_back(std::move(file));
#else
    throw std::runtime_error("Font registration requires Pango 1.56");
#endif
  }

  namespace {
  TextLayout collectLayout(std::shared_ptr<PangoLayout> owner, bool preserveBox) {
    constexpr float scale = PANGO_SCALE;
    auto* layout = owner.get();
    // Constrained RTL paragraphs can have a nonzero logical origin.
    PangoRectangle logical;
    pango_layout_get_extents(layout, nullptr, &logical);
    if (preserveBox) {
      // Pango stores line origins relative to the width supplied for alignment.
      // Keep that origin for paint and editor hit/caret queries.
      logical.width = std::max(pango_layout_get_width(layout), logical.x + logical.width);
      logical.x = 0;
    }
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
      std::unique_ptr<PangoFontDescription, decltype(&pango_font_description_free)> runFont(
        pango_font_describe_with_absolute_size(analysis.font), pango_font_description_free);
      GlyphRun output{std::make_shared<FontFace>(analysis.font),
        pango_font_description_get_size(runFont.get()) / scale,

        {(bounds.x - logical.x) / scale,
          (pango_layout_iter_get_run_baseline(iter) - logical.y) / scale},
        {},
        bool(analysis.level & 1)};
      output.logicalBounds = {(bounds.x - logical.x) / scale, (bounds.y - logical.y) / scale,
        bounds.width / scale, bounds.height / scale};
      for (auto* item = analysis.extra_attrs; item; item = item->next) {
        auto* attr = static_cast<PangoAttribute*>(item->data);
        switch (attr->klass->type) {
          case PANGO_ATTR_UNDERLINE: output.underline = true; break;
          case PANGO_ATTR_STRIKETHROUGH: output.strike = true; break;
          case PANGO_ATTR_BACKGROUND: output.highlight = true; break;
          default: break;
        }
      }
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
    result.positions =
      std::make_shared<TextLayout::Positions>(std::move(owner),
        logical);
    return result;
  }
  } // namespace

  TextLayout TextLayout::aligned(float width) const {
    if (!positions || !std::isfinite(width) || width < 0
      || double(width) >= double(INT_MAX) / PANGO_SCALE) return *this;
    auto* old = positions->layout.get();
    // Never narrow below any already shaped line. This preserves existing
    // clipping rather than inserting narrower breaks in arrange().
    int longest = 0;
    for (auto* line = pango_layout_get_lines_readonly(old); line; line = line->next) {
      PangoRectangle logical;
      pango_layout_line_get_extents(static_cast<PangoLayoutLine*>(line->data), nullptr, &logical);
      longest = std::max(longest, logical.width);
    }
    const int alignedWidth = std::max(longest, static_cast<int>(width * PANGO_SCALE));
    if (positions->origin.x == 0 && pango_layout_get_width(old) == alignedWidth
      && size.width == alignedWidth / float(PANGO_SCALE)) return *this;
    std::shared_ptr<PangoLayout> copy(pango_layout_copy(old), g_object_unref);
    pango_layout_set_width(copy.get(), alignedWidth);
    return collectLayout(std::move(copy), true);
  }

  TextLayout TextLayoutEngine::layout(std::string_view utf8,
    const FontDescriptor& font, float maxWidth) const {
    return layoutImpl(utf8, font, maxWidth, nullptr);
  }

  TextLayout TextLayoutEngine::layout(const core::RichText& rich,
    const FontDescriptor& font, float maxWidth) const {
    const auto runs = rich.runs();
    std::string plain;
    for (const auto& run : runs) plain += run.text;
    return layoutImpl(plain, font, maxWidth, &runs);
  }

  TextLayout TextLayoutEngine::layoutImpl(std::string_view utf8,
    const FontDescriptor& font, float maxWidth,
    const std::vector<core::RichText::Run>* runs) const {
    constexpr float scale = PANGO_SCALE;
    constexpr double maxLogicalSize = double(INT_MAX) / scale;
    if (utf8.size() > INT_MAX
      || (!utf8.empty() && !g_utf8_validate(utf8.data(), utf8.size(), nullptr))
      || !(font.size > 0 && double(font.size) < maxLogicalSize) || !std::isfinite(maxWidth)
      || double(maxWidth) >= maxLogicalSize) {
      throw std::invalid_argument("Invalid UTF-8 or layout dimensions");
    }
    std::unique_ptr<PangoContext, decltype(&g_object_unref)> contextOwner(
      pango_font_map_create_context(fonts_->map),
      g_object_unref);
    auto* context = contextOwner.get();
    std::unique_ptr<PangoLayout, decltype(&g_object_unref)> layoutOwner(pango_layout_new(context),
      g_object_unref);
    auto* layout = layoutOwner.get();
    const bool rtl = font.rightToLeft.value_or(font.fallbackRightToLeft);
    pango_context_set_base_dir(context, rtl ? PANGO_DIRECTION_RTL : PANGO_DIRECTION_LTR);
    pango_layout_set_auto_dir(layout, !font.rightToLeft.has_value());
    pango_layout_set_alignment(layout, rtl ? PANGO_ALIGN_RIGHT : PANGO_ALIGN_LEFT);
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
    if (runs) {
      std::unique_ptr<PangoAttrList, decltype(&pango_attr_list_unref)> attrs(pango_attr_list_new(), pango_attr_list_unref);
      unsigned offset = 0;
      for (const auto& run : *runs) {
        const auto end = offset + static_cast<unsigned>(run.text.size());
        auto add = [&](PangoAttribute* attr) {
          attr->start_index = offset; attr->end_index = end;
          pango_attr_list_insert(attrs.get(), attr);
        };
        if (run.style.bold) add(pango_attr_weight_new(PANGO_WEIGHT_BOLD));
        if (run.style.italic) add(pango_attr_style_new(PANGO_STYLE_ITALIC));
        if (run.style.underline) add(pango_attr_underline_new(PANGO_UNDERLINE_SINGLE));
        if (run.style.strike) add(pango_attr_strikethrough_new(TRUE));
        if (run.style.highlight) add(pango_attr_background_new(65535, 65535, 0));
        if (run.style.monospace) add(pango_attr_family_new("Monospace"));
        if (run.style.scale != 1) add(pango_attr_scale_new(run.style.scale));
        if (run.style.rise != 0) {
          const double rise = double(run.style.rise) * font.size * scale;
          if (rise < INT_MIN || rise > INT_MAX)
            throw std::invalid_argument("Inline baseline adjustment exceeds layout limits");
          add(pango_attr_rise_new(static_cast<int>(rise)));
        }
        offset = end;
      }
      pango_layout_set_attributes(layout, attrs.get());
    }
    if (maxWidth >= 0) {
      pango_layout_set_width(layout, static_cast<int>(maxWidth * scale));
      pango_layout_set_wrap(layout, PANGO_WRAP_WORD_CHAR);
    }
    return collectLayout(std::shared_ptr<PangoLayout>(std::move(layoutOwner)), false);
  }
}  // namespace ladybyte::text
