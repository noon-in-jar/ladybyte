#include <ladybyte/graphics/renderer.h>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

#include "font_face.h"

namespace ladybyte::graphics {
  namespace {
    struct Playback {
        cairo_t* cr;

        void color(Color c) {
          cairo_set_source_rgba(cr, c.red / 255., c.green / 255., c.blue / 255., c.alpha / 255.);
        }

        void operator()(Save) const {
          cairo_save(cr);
        }

        void operator()(Restore) const {
          cairo_restore(cr);
        }

        void operator()(Translate t) const {
          cairo_translate(cr, t.offset.x, t.offset.y);
        }

        void operator()(const Transform& t) const {
          const auto& m = t.matrix;
          cairo_matrix_t matrix{m[0][0], m[0][1], m[1][0], m[1][1], m[2][0], m[2][1]};
          cairo_transform(cr, &matrix);
        }

        void operator()(ClipRect clip) const {
          auto r = clip.rect;
          cairo_rectangle(cr, r.x, r.y, r.width, r.height);
          cairo_clip(cr);
        }

        void operator()(const DrawRect& d) {
          auto [x, y, w, h] = d.rect;
          if (w <= 0 || h <= 0) {
            return;
          }
          auto r = std::min({d.radius, w / 2, h / 2});
          if (r <= 0) {
            cairo_rectangle(cr, x, y, w, h);
          } else {
            constexpr auto q = std::numbers::pi / 2;
            cairo_arc(cr, x + w - r, y + r, r, -q, 0);
            cairo_arc(cr, x + w - r, y + h - r, r, 0, q);
            cairo_arc(cr, x + r, y + h - r, r, q, 2 * q);
            cairo_arc(cr, x + r, y + r, r, 2 * q, 3 * q);
            cairo_close_path(cr);
          }
          finish(d.paint);
        }

        void operator()(const DrawPath& d) {
          for (const auto& segment : d.path.segments) {
            auto [verb, p, a, b] = segment;
            switch (verb) {
              case Path::Verb::Move:
                cairo_move_to(cr, p.x, p.y);
                break;
              case Path::Verb::Line:
                cairo_line_to(cr, p.x, p.y);
                break;
              case Path::Verb::Cubic:
                cairo_curve_to(cr, a.x, a.y, b.x, b.y, p.x, p.y);
                break;
              case Path::Verb::Close:
                cairo_close_path(cr);
                break;
            }
          }
          finish(d.paint);
        }

        void operator()(const DrawEllipse& d) {
          auto [x, y, w, h] = d.rect;
          if (w <= 0 || h <= 0) {
            return;
          }
          cairo_save(cr);
          cairo_translate(cr, x + w / 2, y + h / 2);
          cairo_scale(cr, w / 2, h / 2);
          cairo_arc(cr, 0, 0, 1, 0, 2 * std::numbers::pi);
          cairo_close_path(cr);
          // Restore user space before stroking so width stays uniform.
          cairo_restore(cr);
          finish(d.paint);
        }

        void gradient(cairo_pattern_t* pattern, const std::vector<Stop>& stops, float opacity) {
          for (auto [offset, c] : stops) {
            cairo_pattern_add_color_stop_rgba(pattern,
              offset,
              c.red / 255.,
              c.green / 255.,
              c.blue / 255.,
              opacity * c.alpha / 255.);
          }
          cairo_set_source(cr, pattern);
          cairo_pattern_destroy(pattern);
        }

        void finish(const Paint& p) {
          cairo_save(cr);
          cairo_set_operator(cr,
            p.composite == Composite::Add        ? CAIRO_OPERATOR_ADD
              : p.composite == Composite::Source ? CAIRO_OPERATOR_SOURCE
                                                 : CAIRO_OPERATOR_OVER);
          auto opacity = std::clamp(p.opacity, 0.f, 1.f);
          if (auto* g = std::get_if<LinearGradient>(&p.gradient)) {
            gradient(cairo_pattern_create_linear(g->start.x, g->start.y, g->end.x, g->end.y),
              g->stops,
              opacity);
          } else if (auto* radial = std::get_if<RadialGradient>(&p.gradient)) {
            auto x = radial->center.x, y = radial->center.y;
            gradient(cairo_pattern_create_radial(x, y, 0, x, y, radial->radius),
              radial->stops,
              opacity);
          } else {
            auto c = p.color;
            cairo_set_source_rgba(cr,
              c.red / 255.,
              c.green / 255.,
              c.blue / 255.,
              opacity * c.alpha / 255.);
          }
          if (p.style == PaintStyle::Fill) {
            cairo_fill(cr);
          } else if (p.strokeWidth > 0) {
            cairo_set_line_width(cr, p.strokeWidth);
            cairo_set_line_cap(cr,
              p.cap == Cap::Round      ? CAIRO_LINE_CAP_ROUND
                : p.cap == Cap::Square ? CAIRO_LINE_CAP_SQUARE
                                       : CAIRO_LINE_CAP_BUTT);
            cairo_set_line_join(cr,
              p.join == Join::Round     ? CAIRO_LINE_JOIN_ROUND
                : p.join == Join::Bevel ? CAIRO_LINE_JOIN_BEVEL
                                        : CAIRO_LINE_JOIN_MITER);
            cairo_set_dash(cr, p.dashes.data(), static_cast<int>(p.dashes.size()), p.dashOffset);
            cairo_stroke(cr);
          } else {
            cairo_new_path(cr);
          }
          cairo_restore(cr);
        }

        void operator()(const DrawImage& d) {
          auto [x, y, w, h] = d.source;
          auto dest = d.destination;
          auto width = d.image->size().width;
          auto stride = cairo_format_stride_for_width(CAIRO_FORMAT_ARGB32, width);
          if (stride < 0) {
            throw std::invalid_argument("Image too wide");
          }
          // Cairo's source-only wrapper takes a mutable pointer. The retained list owns
          // the bytes until after restore releases the pattern. Never draw into it.
          auto* first = d.image->pixels().data() + static_cast<std::size_t>(y) * width + x;
          auto* bytes = reinterpret_cast<unsigned char*>(const_cast<std::uint32_t*>(first));
          auto* surface =
            cairo_image_surface_create_for_data(bytes, CAIRO_FORMAT_ARGB32, w, h, stride);
          cairo_save(cr);
          cairo_translate(cr, dest.x, dest.y);
          cairo_scale(cr, dest.width / w, dest.height / h);
          cairo_rectangle(cr, 0, 0, w, h);
          cairo_clip(cr);
          cairo_set_source_surface(cr, surface, 0, 0);
          cairo_surface_destroy(surface);
          auto* pattern = cairo_get_source(cr);
          cairo_pattern_set_extend(pattern, CAIRO_EXTEND_PAD);
          cairo_pattern_set_filter(pattern,
            d.filter == Filter::Nearest ? CAIRO_FILTER_NEAREST : CAIRO_FILTER_BILINEAR);
          cairo_paint_with_alpha(cr, d.opacity);
          cairo_restore(cr);
        }

        void operator()(const DrawGlyphRun& d) {
          if (!d.run.font) {
            throw std::invalid_argument("Missing glyph font");
          }
          auto runColor = [&](core::InlineColor c) { color({c.red,c.green,c.blue,c.alpha}); };
          if (d.run.background || d.run.highlight) {
            runColor(d.run.background.value_or(core::InlineColor{255,255,0,255}));
            const auto& b = d.run.logicalBounds;
            cairo_rectangle(cr, d.position.x + b.x, d.position.y + b.y, b.width, b.height);
            cairo_fill(cr);
          }
          if (d.run.foreground) runColor(*d.run.foreground);
          else if (d.run.highlight && !d.run.background) cairo_set_source_rgb(cr, 0, 0, 0);
          else color(d.color);
          std::unique_ptr<PangoGlyphString, decltype(&pango_glyph_string_free)> glyphsOwner(
            pango_glyph_string_new(),
            pango_glyph_string_free);
          auto* glyphs = glyphsOwner.get();
          pango_glyph_string_set_size(glyphs, static_cast<int>(d.run.glyphs.size()));
          for (int i = 0; i < glyphs->num_glyphs; ++i) {
            auto g = d.run.glyphs[i];
            auto units = [](float v) {
              return static_cast<int>(v * PANGO_SCALE);
            };
            glyphs->glyphs[i] = {g.id,
              {units(g.advance.x), units(g.offset.x), units(g.offset.y)},
              {}};
            glyphs->log_clusters[i] = static_cast<int>(g.cluster);
          }
          cairo_move_to(cr, d.position.x + d.run.origin.x, d.position.y + d.run.origin.y);
          pango_cairo_show_glyph_string(cr, d.run.font->font, glyphs);
          cairo_new_path(cr);
          if (d.run.underline || d.run.strike) {
            std::unique_ptr<PangoFontMetrics, decltype(&pango_font_metrics_unref)> metrics(
              pango_font_get_metrics(d.run.font->font, nullptr), pango_font_metrics_unref);
            const auto line = [&](int position, int thickness) {
              const auto height = std::max(1.0, double(thickness) / PANGO_SCALE);
              cairo_rectangle(cr, d.position.x + d.run.logicalBounds.x,
                d.position.y + d.run.origin.y - double(position) / PANGO_SCALE - height / 2,
                d.run.logicalBounds.width, height);
              cairo_fill(cr);
            };
            if (d.run.underline) line(pango_font_metrics_get_underline_position(metrics.get()),
              pango_font_metrics_get_underline_thickness(metrics.get()));
            if (d.run.strike) line(pango_font_metrics_get_strikethrough_position(metrics.get()),
              pango_font_metrics_get_strikethrough_thickness(metrics.get()));
          }
        }
    };
  }  // namespace

  core::Result<void, Error> CairoRenderer::render(const DisplayList& list,
    Surface& surface,
    float scale,
    Color background) const {
    auto size = surface.getSize();
    if (!size) {
      return std::unexpected(size.error());
    }
    if (!std::isfinite(scale) || scale <= 0) {
      return std::unexpected(Error{ErrorCode::DrawFailed, "Invalid scale"});
    }
    std::unique_ptr<cairo_surface_t, decltype(&cairo_surface_destroy)> image(
      cairo_image_surface_create(CAIRO_FORMAT_RGB24, size->width, size->height),
      cairo_surface_destroy);
    std::unique_ptr<cairo_t, decltype(&cairo_destroy)> cr(cairo_create(image.get()), cairo_destroy);
    Playback playback{cr.get()};
    background.alpha = 255;
    playback.color(background);
    cairo_paint(cr.get());
    cairo_scale(cr.get(), scale, scale);
    for (auto& command : list.commands()) {
      std::visit(playback, command);
    }
    auto status = cairo_status(cr.get());
    if (status != CAIRO_STATUS_SUCCESS) {
      return std::unexpected(Error{ErrorCode::DrawFailed, cairo_status_to_string(status)});
    }
    cairo_surface_flush(image.get());
    return surface.upload(*size,
      cairo_image_surface_get_data(image.get()),
      cairo_image_surface_get_stride(image.get()));
  }
}  // namespace ladybyte::graphics
