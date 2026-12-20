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

        void operator()(DrawRect d) {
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
          color(d.paint.color);
          if (d.paint.style == PaintStyle::Fill) {
            cairo_fill(cr);
          } else if (d.paint.strokeWidth > 0) {
            cairo_set_line_width(cr, d.paint.strokeWidth);
            cairo_stroke(cr);
          } else {
            cairo_new_path(cr);
          }
        }

        void operator()(const DrawGlyphRun& d) {
          if (!d.run.font) {
            throw std::invalid_argument("Missing glyph font");
          }
          color(d.color);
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
