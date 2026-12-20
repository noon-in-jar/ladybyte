#pragma once
#include <ladybyte/text.h>

#include <span>
#include <variant>

namespace ladybyte::graphics {
  // Straight alpha and sRGB channels, all in [0,255].
  struct Color {
      std::uint8_t red{}, green{}, blue{}, alpha = 255;
  };
  enum class PaintStyle {
    Fill,
    Stroke
  };

  struct Paint {
      Color color;
      float strokeWidth = 1;
      PaintStyle style = PaintStyle::Fill;
  };

  struct Save {};

  struct Restore {};

  struct Translate {
      core::Vec2 offset;
  };

  struct Transform {
      core::Transform2D matrix;
  };

  struct ClipRect {
      core::Rect rect;
  };

  struct DrawRect {
      core::Rect rect;
      Paint paint;
      float radius = 0;
  };

  struct DrawGlyphRun {
      text::GlyphRun run;
      core::Vec2 position;
      Color color;
  };

  using DrawCommand =
    std::variant<Save, Restore, Translate, Transform, ClipRect, DrawRect, DrawGlyphRun>;

  class DisplayList {
    public:
      std::span<const DrawCommand> commands() const {
        return commands_;
      }

      void clear() {
        commands_.clear();
      }

      bool empty() const {
        return commands_.empty();
      }

    private:
      friend class Canvas;
      std::vector<DrawCommand> commands_;
  };

  class Canvas {
    public:
      explicit Canvas(DisplayList& list)
        : list_(list) {
      }

      void save() {
        record(Save{});
      }

      void restore() {
        record(Restore{});
      }

      void translate(core::Vec2 offset) {
        record(Translate{offset});
      }

      void transform(core::Transform2D matrix) {
        record(Transform{matrix});
      }

      void clipRect(core::Rect rect) {
        record(ClipRect{rect});
      }

      void drawRect(core::Rect rect, Paint paint) {
        record(DrawRect{rect, paint});
      }

      void drawRoundedRect(core::Rect rect, float radius, Paint paint) {
        record(DrawRect{rect, paint, radius});
      }

      void drawText(const text::TextLayout& layout, core::Vec2 position, Color color) {
        for (auto& run : layout.runs) {
          record(DrawGlyphRun{run, position, color});
        }
      }

    private:
      void record(DrawCommand command) {
        list_.commands_.push_back(std::move(command));
      }

      DisplayList& list_;
  };
}  // namespace ladybyte::graphics
