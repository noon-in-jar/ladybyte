#include <ladybyte/text.h>

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstring>
#include <stdexcept>
#include <limits>
#include <hb-ot.h>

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

  namespace {
    struct RubyObject {
      // U+FFFC spans three UTF-8 bytes in the projected Pango paragraph.
      std::size_t displayStart{}, logicalStart{}, logicalEnd{};
      TextLayout base, annotation;
      float baseBaseline{}, width{}, gap{};
    };
    struct RubyLayoutData {
      std::string logicalText;
      std::vector<RubyObject> objects;

      // Between atomic ruby objects, logical and projected UTF-8 offsets
      // differ only by a running byte delta. A selection endpoint inside a
      // ruby snaps outward; caret movement treats it as an indivisible object.
      std::size_t display(std::size_t offset, bool trailing = false) const {
        std::size_t logical = 0, projected = 0;
        for (const auto& ruby : objects) {
          if (offset <= ruby.logicalStart) return projected + offset - logical;
          if (offset < ruby.logicalEnd) return ruby.displayStart + (trailing ? 3 : 0);
          logical = ruby.logicalEnd;
          projected = ruby.displayStart + 3;
        }
        return projected + offset - logical;
      }

      std::size_t original(std::size_t offset) const {
        std::size_t logical = 0, projected = 0;
        for (const auto& ruby : objects) {
          if (offset <= ruby.displayStart) return logical + offset - projected;
          if (offset < ruby.displayStart + 3) return ruby.logicalStart;
          logical = ruby.logicalEnd;
          projected = ruby.displayStart + 3;
        }
        return logical + offset - projected;
      }
    };
  }

  struct TextLayout::Positions {
      std::shared_ptr<PangoLayout> layout;
      PangoRectangle origin;
      std::shared_ptr<const RubyLayoutData> ruby;
      struct RubyHit {
        std::size_t start, end;
        core::Rect<float> rect;
        bool rtl;
      };
      std::vector<RubyHit> rubyHits;

      int checked(std::size_t offset, bool trailing = false) const {
        const auto* text = ruby ? ruby->logicalText.c_str() : pango_layout_get_text(layout.get());
        if (offset > std::strlen(text) || (text[offset] & 0xc0) == 0x80) {
          throw std::invalid_argument("Invalid UTF-8 offset");
        }
        return static_cast<int>(ruby ? ruby->display(offset, trailing) : offset);
      }

      std::size_t resolve(int index, int trailing) const {
        auto* text = pango_layout_get_text(layout.get());
        if (index < 0) {
          return 0;
        }
        if (index == G_MAXINT) {
          return ruby ? ruby->logicalText.size() : std::strlen(text);
        }
        const auto projected = static_cast<std::size_t>(g_utf8_offset_to_pointer(text + index, trailing) - text);
        return ruby ? ruby->original(projected) : projected;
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
    for (const auto& ruby : positions->rubyHits) {
      if (ruby.rect.contains(point)) {
        const auto trailing = point.x >= ruby.rect.x + ruby.rect.width/2;
        return trailing != ruby.rtl ? ruby.end : ruby.start;
      }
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
    const auto lo = std::min(a,b), hi = std::max(a,b);
    // Validate UTF-8 endpoints before projecting optional atomic objects.
    positions->checked(lo); positions->checked(hi);
    constexpr float scale = PANGO_SCALE;
    auto collect = [&](std::size_t from, std::size_t to) {
      if (from >= to) return;
      const int start = positions->checked(from), end = positions->checked(to, true);
      std::unique_ptr<PangoLayoutIter, decltype(&pango_layout_iter_free)> iter(
        pango_layout_get_iter(positions->layout.get()), pango_layout_iter_free);
      do {
        auto* line = pango_layout_iter_get_line_readonly(iter.get());
        // Shape-only runs can cause Pango's x ranges to include the next
        // wrapped line's object width. Query ordinary text segments only
        // and use the exact ruby rectangles from collection below.
        const int first = std::max(start, line->start_index);
        const int last = std::min(end, line->start_index + line->length);
        if (first >= last) continue;
        int* ranges;
        int count;
        pango_layout_line_get_x_ranges(line, first, last, &ranges, &count);
        std::unique_ptr<int, decltype(&g_free)> owner(ranges, g_free);
        PangoRectangle box;
        pango_layout_iter_get_line_extents(iter.get(), nullptr, &box);
        for (int i = 0; i < 2 * count; i += 2) {
          result.push_back({(ranges[i] - positions->origin.x) / scale,
            (box.y - positions->origin.y) / scale,
            (ranges[i + 1] - ranges[i]) / scale, box.height / scale});
        }
      } while (pango_layout_iter_next_line(iter.get()));
    };
    if (positions->ruby) {
      auto current = lo;
      for (const auto& object : positions->ruby->objects) {
        if (object.logicalEnd <= lo || object.logicalStart >= hi) continue;
        collect(current, std::min(hi, object.logicalStart));
        current = std::max(current, object.logicalEnd);
        for (const auto& hit : positions->rubyHits)
          if (hit.start == object.logicalStart) result.push_back(hit.rect);
      }
      collect(current, hi);
    } else collect(lo, hi);
    return result;
  }

  std::vector<core::Rect<float>> TextLayout::rubyRowSelection(std::size_t objectStart,
      bool annotation, std::size_t start, std::size_t end) const {
    if(!positions||!positions->ruby)return {};
    const auto& objects=positions->ruby->objects;
    const auto object=std::ranges::lower_bound(objects,objectStart,{},&RubyObject::logicalStart);
    if(object==objects.end()||object->logicalStart!=objectStart)return {};
    const auto hit=std::ranges::find(positions->rubyHits,objectStart,&Positions::RubyHit::start);
    if(hit==positions->rubyHits.end())return {};
    const auto& row=annotation?object->annotation:object->base;
    // Exactly the same origins used by collectLayout when it emits glyphs.
    const auto dx=hit->rect.x+(object->width-row.size.width)/2;
    const auto dy=hit->rect.y+(annotation?0.f:object->annotation.size.height+object->gap);
    auto rects=row.selection(start,end);
    for(auto& rect:rects){rect.x+=dx;rect.y+=dy;}
    return rects;
  }

  struct TextLayoutEngine::Fonts {
#if defined(__APPLE__) || defined(__ANDROID__)
      PangoFontMap* map = createFontMap();
#else
      PangoFontMap* map = pango_cairo_font_map_new();
#endif

      std::vector<std::shared_ptr<const std::filesystem::path>> files;
      // The service lives on the layout thread. Cache only a bounded set
      // of requested descriptors; font registration replaces stale metrics.
      std::vector<std::pair<FontDescriptor,FontMetrics>> metrics;
      unsigned metricSerial{};
      PangoLanguage* metricLanguage{};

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

  FontMetrics TextLayoutEngine::fontMetrics(const FontDescriptor& requested) const {
    constexpr double scale=PANGO_SCALE;
    if(!(requested.size>=0&&double(requested.size)<double(INT_MAX)/scale))
      throw std::invalid_argument("Invalid font metric size");
    if(requested.size==0)return {0.f,0.f,0.f,0.f,0.f,0.f,0.f};
    // Metrics are unshaped and independent of paragraph direction.
    auto font=requested;
    font.rightToLeft.reset();font.fallbackRightToLeft=false;font.lineHeight.reset();
    const auto serial=fontMapSerial();
    auto* language=pango_language_get_default();
    if(fonts_->metricSerial!=serial||fonts_->metricLanguage!=language) {
      fonts_->metrics.clear();fonts_->metricSerial=serial;fonts_->metricLanguage=language;
    }
    auto& cache=fonts_->metrics;
    if(auto found=std::ranges::find(cache,font,&std::pair<FontDescriptor,FontMetrics>::first);found!=cache.end())
      return found->second;

    auto context=std::unique_ptr<PangoContext,decltype(&g_object_unref)>(
      pango_font_map_create_context(fonts_->map),g_object_unref);
    auto description=std::unique_ptr<PangoFontDescription,decltype(&pango_font_description_free)>(
      pango_font_description_new(),pango_font_description_free);
    pango_font_description_set_family(description.get(),font.family.c_str());
    pango_font_description_set_absolute_size(description.get(),font.size*scale);
    if(font.bold)pango_font_description_set_weight(description.get(),PANGO_WEIGHT_BOLD);
    if(font.italic)pango_font_description_set_style(description.get(),PANGO_STYLE_ITALIC);
    auto primary=std::unique_ptr<PangoFont,decltype(&g_object_unref)>(
      pango_font_map_load_font(fonts_->map,context.get(),description.get()),g_object_unref);
    auto fontset=std::unique_ptr<PangoFontset,decltype(&g_object_unref)>(
      pango_font_map_load_fontset(fonts_->map,context.get(),description.get(),language),g_object_unref);
    FontMetrics result;
    auto positive=[](double value)->std::optional<float> {
      if(!std::isfinite(value)||value<=0||value>std::numeric_limits<float>::max())return {};
      return static_cast<float>(value);
    };
    auto glyph=[](PangoFont* selected,hb_codepoint_t character)->std::optional<hb_codepoint_t> {
      if(!selected)return {};
      auto* hb=pango_font_get_hb_font(selected);hb_codepoint_t id{};
      if(!hb||!hb_font_get_nominal_glyph(hb,character,&id)||!id)return {};
      return id;
    };
    if(primary) {
      auto* hb=pango_font_get_hb_font(primary.get());
      auto height=[&](hb_ot_metrics_tag_t tag,hb_codepoint_t character)->std::optional<float> {
        hb_position_t metric{};
        if(hb&&hb_ot_metrics_get_position(hb,tag,&metric))
          if(auto value=positive(metric/scale))return value;
        if(auto id=glyph(primary.get(),character)) {
          PangoRectangle ink{};
          pango_font_get_glyph_extents(primary.get(),*id,&ink,nullptr);
          return positive(-double(ink.y)/scale);
        }
        return {};
      };
      result.xHeight=height(HB_OT_METRICS_TAG_X_HEIGHT,'x');
      result.capHeight=height(HB_OT_METRICS_TAG_CAP_HEIGHT,'H');
      auto metrics=std::unique_ptr<PangoFontMetrics,decltype(&pango_font_metrics_unref)>(
        pango_font_get_metrics(primary.get(),language),pango_font_metrics_unref);
      if(metrics) {
        result.ascent=positive(pango_font_metrics_get_ascent(metrics.get())/scale);
        const auto descent=pango_font_metrics_get_descent(metrics.get());
        if(descent>=0)result.descent=float(descent/scale);
        result.naturalLineHeight=positive(pango_font_metrics_get_height(metrics.get())/scale);
        if(!result.naturalLineHeight&&result.ascent&&result.descent)
          result.naturalLineHeight=*result.ascent+*result.descent;
      }
    }
    auto advance=[&](hb_codepoint_t character)->std::optional<float> {
      if(!fontset)return {};
      auto selected=std::unique_ptr<PangoFont,decltype(&g_object_unref)>(
        pango_fontset_get_font(fontset.get(),character),g_object_unref);
      auto id=glyph(selected.get(),character);
      if(!id)return {}; // No .notdef measurement or invented CJK width.
      PangoRectangle logical{};
      pango_font_get_glyph_extents(selected.get(),*id,nullptr,&logical);
      // A genuine zero advance is possible; distinguish it from no glyph.
      if(logical.width<0)return {};
      return float(logical.width/scale);
    };
    result.zeroAdvance=advance('0');
    result.ideographicAdvance=advance(0x6C34);
    constexpr std::size_t cacheLimit=256;
    if(cache.size()>=cacheLimit)cache.erase(cache.begin());
    cache.emplace_back(std::move(font),result);
    return result;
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
  TextLayout collectLayout(std::shared_ptr<PangoLayout> owner, bool preserveBox,
      std::shared_ptr<const RubyLayoutData> ruby = {}) {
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
    std::vector<TextLayout::Positions::RubyHit> rubyHits;
    do {
      auto* run = pango_layout_iter_get_run_readonly(iter);
      if (!run) {
        continue;
      }
      // Pango reserves the object's measured inline width and full height.
      // Draw the two real shaped rows in that precise visual slot instead
      // of drawing the otherwise invisible replacement glyph.
      if (ruby) {
        const auto object = std::ranges::lower_bound(ruby->objects,
          static_cast<std::size_t>(run->item->offset), {}, &RubyObject::displayStart);
        if (object != ruby->objects.end() &&
            object->displayStart == static_cast<std::size_t>(run->item->offset)) {
          PangoRectangle bounds;
          pango_layout_iter_get_run_extents(iter, nullptr, &bounds);
          const float baseline = (pango_layout_iter_get_run_baseline(iter) - logical.y) / scale;
          // Even if identical adjacent shapes share a Pango item, preserve
          // each object's retained rows and visual offset independently.
          const auto itemEnd = static_cast<std::size_t>(run->item->offset + run->item->length);
          for (auto current = object; current != ruby->objects.end() && current->displayStart < itemEnd; ++current) {
            float x = (bounds.x - logical.x) / scale;
            if (run->item->length > 3) {
              PangoRectangle cell;
              pango_layout_index_to_pos(layout, static_cast<int>(current->displayStart), &cell);
              x = (std::min(cell.x, cell.x+cell.width) - logical.x) / scale;
            }
            const float baseTop = baseline - current->baseBaseline;
            const float annotationTop = baseTop - current->annotation.size.height - current->gap;
            rubyHits.push_back({current->logicalStart, current->logicalEnd,
              {x, annotationTop, current->width,
               current->base.size.height + current->annotation.size.height + current->gap},
              bool(run->item->analysis.level & 1)});
            const auto append = [&](const TextLayout& row, float top, bool annotation) {
              const float dx = x + (current->width - row.size.width) / 2;
              for (auto glyphRun : row.runs) {
                glyphRun.origin.x += dx;
                glyphRun.origin.y += top;
                glyphRun.logicalBounds.x += dx;
                glyphRun.logicalBounds.y += top;
                for (auto& glyph : glyphRun.glyphs)
                  glyph.cluster = static_cast<std::uint32_t>(current->logicalStart + (annotation ? 0 : glyph.cluster));
                result.runs.push_back(std::move(glyphRun));
              }
            };
            append(current->base, baseTop, false);
            append(current->annotation, annotationTop, true);
          }
          continue;
        }
      }
      auto& analysis = run->item->analysis;
      if (!analysis.font) {
        throw std::runtime_error("No resolved font");
      }
      PangoRectangle bounds;
      pango_layout_iter_get_run_extents(iter, nullptr, &bounds);
      std::unique_ptr<PangoFontDescription, decltype(&pango_font_description_free)> runFont(
        pango_font_describe_with_absolute_size(analysis.font), pango_font_description_free);
      // Zero-sized text has retained logical positions but must never
      // emit raster glyphs or decorations from the font backend.
      if(pango_font_description_get_size(runFont.get())==0)continue;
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
          case PANGO_ATTR_FOREGROUND: case PANGO_ATTR_BACKGROUND: {
            auto* color = reinterpret_cast<PangoAttrColor*>(attr);
            auto value = core::InlineColor{static_cast<std::uint8_t>(color->color.red / 257),
              static_cast<std::uint8_t>(color->color.green / 257), static_cast<std::uint8_t>(color->color.blue / 257)};
            if (attr->klass->type == PANGO_ATTR_FOREGROUND) output.foreground = value;
            else { output.background = value; output.highlight = true; }
            break;
          }
          default: break;
        }
      }
      for (auto* item = analysis.extra_attrs; item; item = item->next) {
        auto* attr = static_cast<PangoAttribute*>(item->data);
        if (attr->klass->type == PANGO_ATTR_FOREGROUND_ALPHA && output.foreground)
          output.foreground->alpha = static_cast<std::uint8_t>(reinterpret_cast<PangoAttrInt*>(attr)->value / 257);
        if (attr->klass->type == PANGO_ATTR_BACKGROUND_ALPHA && output.background)
          output.background->alpha = static_cast<std::uint8_t>(reinterpret_cast<PangoAttrInt*>(attr)->value / 257);
      }
      for (int i = 0; i < run->glyphs->num_glyphs; ++i) {
        auto& glyph = run->glyphs->glyphs[i];
        auto g = glyph.geometry;
        output.glyphs.push_back({glyph.glyph,
          {g.x_offset / scale, g.y_offset / scale},
          {g.width / scale, 0},
          static_cast<std::uint32_t>(ruby ? ruby->original(run->item->offset + run->glyphs->log_clusters[i])
            : run->item->offset + run->glyphs->log_clusters[i])});
      }
      result.runs.push_back(std::move(output));
    } while (pango_layout_iter_next_run(iter));
    result.positions =
      std::make_shared<TextLayout::Positions>(std::move(owner),
        logical, std::move(ruby), std::move(rubyHits));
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
    return collectLayout(std::move(copy), true, positions->ruby);
  }

  TextLayout TextLayoutEngine::layout(std::string_view utf8,
    const FontDescriptor& font, float maxWidth) const {
    return layoutImpl(utf8, font, maxWidth, nullptr);
  }

  TextLayout TextLayoutEngine::layout(const core::RichText& rich,
    const FontDescriptor& font, float maxWidth) const {
    return layout(rich.runs(), font, maxWidth);
  }

  TextLayout TextLayoutEngine::layout(const std::vector<core::RichText::Run>& runs,
    const FontDescriptor& font, float maxWidth) const {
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
      || !(font.size >= 0 && double(font.size) < maxLogicalSize) || !std::isfinite(maxWidth)
      || double(maxWidth) >= maxLogicalSize) {
      throw std::invalid_argument("Invalid UTF-8 or layout dimensions");
    }
    std::shared_ptr<RubyLayoutData> ruby;
    std::vector<core::RichText::Run> projectedRuns;
    std::string projected;
    if (runs && std::ranges::any_of(*runs, [](const auto& r) { return bool(r.ruby); })) {
      ruby = std::make_shared<RubyLayoutData>();
      ruby->logicalText = std::string(utf8);
      std::size_t logical = 0;
      const auto shapeRow = [&](const std::vector<core::RichText::Run>& row) {
        std::string value;
        for (const auto& r : row) value += r.text;
        return layoutImpl(value, font, -1, &row);
      };
      for (const auto& run : *runs) {
        if (run.ruby) {
          auto base = shapeRow(run.ruby->base);
          auto annotation = shapeRow(run.ruby->annotation);
          const float baseline = (pango_layout_get_baseline(base.positions->layout.get())
            - base.positions->origin.y) / float(PANGO_SCALE);
          const float width = std::max(base.size.width, annotation.size.width);
          const float runSize=run.style.fontSize.value_or(font.size*run.style.scale);
          const float gap = (base.size.height>0||annotation.size.height>0||base.size.width>0||annotation.size.width>0)
            ? std::max(1.f,runSize*.08f):0.f;
          if (!std::isfinite(width) || double(width) >= maxLogicalSize ||
              double(base.size.height) + annotation.size.height + gap >= maxLogicalSize)
            throw std::invalid_argument("Ruby layout exceeds Pango dimensions");
          ruby->objects.push_back({projected.size(), logical, logical + run.text.size(),
            std::move(base), std::move(annotation), baseline, width, gap});
          auto slot = run;
          // A three-byte placeholder with the base's directional class
          // preserves bidi paragraph order (including a ruby-only line).
          // Pango never draws this character; its shape attribute reserves
          // exactly the measured object rectangle.
          G_GNUC_BEGIN_IGNORE_DEPRECATIONS
          const auto direction = pango_find_base_dir(run.text.data(), static_cast<int>(run.text.size()));
          G_GNUC_END_IGNORE_DEPRECATIONS
          slot.text = direction == PANGO_DIRECTION_RTL ? "\xef\xac\xa1"
            : direction == PANGO_DIRECTION_LTR ? "\xef\xbc\xa1" : "\xef\xbf\xbc";
          projected += slot.text;
          projectedRuns.push_back(std::move(slot));
        } else {
          projected += run.text;
          projectedRuns.push_back(run);
        }
        logical += run.text.size();
      }
      if (projected.size() > INT_MAX) throw std::invalid_argument("Ruby text exceeds Pango dimensions");
      utf8 = projected;
      runs = &projectedRuns;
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
    if (runs||font.lineHeight||font.size==0) {
      std::unique_ptr<PangoAttrList, decltype(&pango_attr_list_unref)> attrs(pango_attr_list_new(), pango_attr_list_unref);
      auto explicitHeight=[&](const std::optional<LineHeight>& line,float size)->std::optional<int> {
        if(!line||line->kind==LineHeight::Kind::Normal)return {};
        double value=line->value;
        if(line->kind==LineHeight::Kind::Factor)value*=size;
        if(!std::isfinite(value)||value<0||value*scale>=INT_MAX)
          throw std::invalid_argument("Invalid line-height for text layout");
        return int(std::round(value*scale));
      };
      if(font.size==0) {
        auto* fallback=pango_attr_fallback_new(FALSE);
        fallback->start_index=0;fallback->end_index=G_MAXUINT;
        pango_attr_list_insert(attrs.get(),fallback);
      }
      const auto paragraphHeight=explicitHeight(font.lineHeight,font.size);
      if(auto height=paragraphHeight; height && !runs) {
        auto* attr=pango_attr_line_height_new_absolute(*height);
        // Include trailing and empty paragraphs, not just existing glyphs.
        attr->start_index=0;attr->end_index=G_MAXUINT;
        pango_attr_list_insert(attrs.get(),attr);
      }
      unsigned offset = 0;
      if(runs)for (const auto& run : *runs) {
        const auto end = offset + static_cast<unsigned>(run.text.size());
        auto add = [&](PangoAttribute* attr) {
          attr->start_index = offset; attr->end_index = end;
          pango_attr_list_insert(attrs.get(), attr);
        };
        const auto line=run.style.lineHeight ? run.style.lineHeight : font.lineHeight;
        const float runSize=run.style.fontSize.value_or(font.size*run.style.scale);
        if(!std::isfinite(runSize)||runSize<0||runSize>=maxLogicalSize)
          throw std::invalid_argument("Invalid inline font size");
        auto inlineHeight=explicitHeight(line,runSize);
        // Keep the paragraph strut as a lower bound. Normal runs use their
        // actual face, not the inherited explicit absolute attribute.
        if (paragraphHeight || inlineHeight) {
          if (!inlineHeight) {
            auto face=font;
            face.size=runSize;
            face.bold=run.style.boldOverride.value_or(run.style.bold||font.bold);
            face.italic=run.style.italicOverride.value_or(run.style.italic||font.italic);
            if(run.style.family)face.family=*run.style.family;
            else if(run.style.monospace)face.family="Monospace";
            if(auto natural=fontMetrics(face).naturalLineHeight)
              inlineHeight=explicitHeight(LineHeight{LineHeight::Kind::Length,*natural},face.size);
          }
          auto strut=paragraphHeight;
          if (!strut) if (auto natural=fontMetrics(font).naturalLineHeight)
            strut=explicitHeight(LineHeight{LineHeight::Kind::Length,*natural},font.size);
          if(strut&&inlineHeight)*inlineHeight=std::max(*strut,*inlineHeight);
        }
        if (run.ruby && ruby) {
          const auto& object = *std::ranges::lower_bound(ruby->objects, static_cast<std::size_t>(offset),
            {}, &RubyObject::displayStart);
          // Keep the entire base/reading together as a single line wrapping
          // atom. This shape's origin is the base baseline, and its logical
          // rectangle reserves annotation ascent and base descent.
          PangoRectangle shape{0,
            -static_cast<int>(std::ceil((object.baseBaseline + object.annotation.size.height + object.gap) * scale)),
            static_cast<int>(std::ceil(object.width * scale)),
            static_cast<int>(std::ceil((object.base.size.height + object.annotation.size.height + object.gap) * scale))};
          add(pango_attr_shape_new(&shape, &shape));
          if(inlineHeight)*inlineHeight=std::max(*inlineHeight,shape.height);
        }
        if(inlineHeight&&end>offset) {
          auto* attr=pango_attr_line_height_new_absolute(*inlineHeight);attr->start_index=offset;attr->end_index=end;
          pango_attr_list_change(attrs.get(),attr);
        }
        if (run.style.boldOverride || run.style.bold) add(pango_attr_weight_new(run.style.boldOverride.value_or(run.style.bold) ? PANGO_WEIGHT_BOLD : PANGO_WEIGHT_NORMAL));
        if (run.style.italicOverride || run.style.italic) add(pango_attr_style_new(run.style.italicOverride.value_or(run.style.italic) ? PANGO_STYLE_ITALIC : PANGO_STYLE_NORMAL));
        if (run.style.underline) add(pango_attr_underline_new(PANGO_UNDERLINE_SINGLE));
        if (run.style.strike) add(pango_attr_strikethrough_new(TRUE));
        auto paint = [&](const core::InlineColor& c, bool foreground) {
          add(foreground ? pango_attr_foreground_new(c.red * 257, c.green * 257, c.blue * 257)
                         : pango_attr_background_new(c.red * 257, c.green * 257, c.blue * 257));
          add(foreground ? pango_attr_foreground_alpha_new(c.alpha * 257)
                         : pango_attr_background_alpha_new(c.alpha * 257));
        };
        if (run.style.background) paint(*run.style.background, false);
        else if (run.style.highlight) paint({255,255,0,255}, false);
        if (run.style.foreground) paint(*run.style.foreground, true);
        else if (run.style.highlight) paint({0,0,0,255}, true);
        if (run.style.family) add(pango_attr_family_new(run.style.family->c_str()));
        else if (run.style.monospace) add(pango_attr_family_new("Monospace"));
        if (run.style.fontSize) add(pango_attr_size_new_absolute(int(std::round(runSize*scale))));
        else if (run.style.scale != 1) add(pango_attr_scale_new(run.style.scale));
        // No visible glyphs need fallback at zero; disabling it also avoids
        // asking a system fallback face to resolve zero-size emoji fonts.
        if(runSize==0 || font.size==0) {
          auto* fallback=pango_attr_fallback_new(runSize>0);
          fallback->start_index=offset;fallback->end_index=end;
          pango_attr_list_change(attrs.get(),fallback);
        }
        if (run.style.rise != 0) {
          const double rise = double(run.style.rise) * font.size * scale;
          if (rise < INT_MIN || rise > INT_MAX)
            throw std::invalid_argument("Inline baseline adjustment exceeds layout limits");
          add(pango_attr_rise_new(static_cast<int>(rise)));
        }
        offset = end;
      }
      if(runs && paragraphHeight) {
        auto* attr=pango_attr_line_height_new_absolute(*paragraphHeight);
        attr->start_index=offset;attr->end_index=G_MAXUINT;
        pango_attr_list_insert(attrs.get(),attr);
      }
      pango_layout_set_attributes(layout, attrs.get());
    }
    if (maxWidth >= 0) {
      pango_layout_set_width(layout, static_cast<int>(maxWidth * scale));
      pango_layout_set_wrap(layout, PANGO_WRAP_WORD_CHAR);
    }
    return collectLayout(std::shared_ptr<PangoLayout>(std::move(layoutOwner)), false, std::move(ruby));
  }
}  // namespace ladybyte::text
