#pragma once
#include <ladybyte/core/geometry.h>
#include <ladybyte/core/math/types.h>
#include <ladybyte/text.h>

#include <span>
#include <variant>

/// Logical display lists and software window rendering.
namespace ladybyte::graphics {
  /// Straight alpha and sRGB channels in the range 0 to 255.
  struct Color {
      std::uint8_t red{}, green{}, blue{}, alpha = 255;
  };
  /// Choose interior fill or outline stroke.
  enum class PaintStyle {
    Fill,
    Stroke
  };

  /// Shape color, logical stroke width and painting mode.
  struct Paint {
      Color color;
      float strokeWidth = 1;
      PaintStyle style = PaintStyle::Fill;
  };

  /// Push the active transform and clip.
  struct Save {};

  /// Pop a previously saved graphics state.
  struct Restore {};

  /// Logical offset applied to subsequent commands.
  struct Translate {
      math::Vec2 offset{};
  };

  /// Homogeneous local transform for subsequent commands.
  struct Transform {
      math::Mat3 matrix{1};
  };

  /// Intersect the active clip with a logical rectangle.
  struct ClipRect {
      core::Rect<float> rect;
  };

  /// Rectangle with paint and optional rounded corner radius.
  struct DrawRect {
      core::Rect<float> rect;
      Paint paint;
      float radius = 0;
  };

  /// Positioned visual run retaining its font for playback.
  struct DrawGlyphRun {
      text::GlyphRun run;
      math::Vec2 position{};
      Color color;
  };

  /// One value-owned recording operation.
  using DrawCommand =
    std::variant<Save, Restore, Translate, Transform, ClipRect, DrawRect, DrawGlyphRun>;

  /// Owns recorded commands and glyph data in playback order.
  class DisplayList {
    public:
      /// Borrow commands until mutation or destruction.
      std::span<const DrawCommand> commands() const {
        return commands_;
      }

      /// Discard recorded operations.
      void clear() {
        commands_.clear();
      }

      /// True when there are no recorded commands.
      bool empty() const {
        return commands_.empty();
      }

    private:
      friend class Canvas;
      std::vector<DrawCommand> commands_;
  };

  /// Records logical coordinates without accessing a window.
  class Canvas {
    public:
      /// Borrow list for the canvas lifetime. Existing commands remain.
      explicit Canvas(DisplayList& list)
        : list_(list) {
      }

      /// Push graphics state during playback.
      void save() {
        record(Save{});
      }

      /// Restore the most recent unmatched save.
      void restore() {
        record(Restore{});
      }

      /// Offset subsequent drawing by a logical vector.
      void translate(math::Vec2 offset) {
        record(Translate{offset});
      }

      /// Compose a local transform with the current matrix.
      void transform(core::Transform2D transform) {
        record(Transform{transform.matrix()});
      }

      /// Intersect the current clip with rect.
      void clipRect(core::Rect<float> rect) {
        record(ClipRect{rect});
      }

      /// Record a filled or stroked rectangle.
      void drawRect(core::Rect<float> rect, Paint paint) {
        record(DrawRect{rect, paint});
      }

      /// Record a rectangle with logical corner radius.
      void drawRoundedRect(core::Rect<float> rect, float radius, Paint paint) {
        record(DrawRect{rect, paint, radius});
      }

      /// Copy each visual glyph run with a common layout origin and color.
      void drawText(const text::TextLayout& layout, math::Vec2 position, Color color) {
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
