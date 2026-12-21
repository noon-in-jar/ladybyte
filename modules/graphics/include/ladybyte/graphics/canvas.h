#pragma once
#include <ladybyte/core/geometry.h>
#include <ladybyte/core/math/types.h>
#include <ladybyte/graphics/image.h>
#include <ladybyte/text.h>

#include <span>
#include <variant>
#include <vector>

/// Logical display lists and software window rendering.
namespace ladybyte::graphics {
  /// Straight alpha and sRGB channels in the range 0 to 255.
  struct Color {
      std::uint8_t red{}, green{}, blue{}, alpha = 255;

      bool operator==(const Color&) const = default;
  };
  /// Choose interior fill or outline stroke.
  enum class PaintStyle {
    Fill,
    Stroke
  };

  /// Endpoints of open strokes.
  enum class Cap {
    Butt,
    Round,
    Square
  };
  /// Corners between stroke segments.
  enum class Join {
    Miter,
    Round,
    Bevel
  };
  /// Source over destination, replacement, or additive blending.
  enum class Composite {
    Over,
    Source,
    Add
  };

  /// Normalized gradient offset and straight color.
  struct Stop {
      double offset;
      Color color;
  };

  /// Gradient between two points in user space.
  struct LinearGradient {
      math::Vec2 start, end;
      std::vector<Stop> stops;
  };

  /// Gradient from center to the outer radius.
  struct RadialGradient {
      math::Vec2 center;
      float radius;
      std::vector<Stop> stops;
  };

  /// Ordered subpaths in logical coordinates. Start each with moveTo.
  struct Path {
      enum class Verb {
        Move,
        Line,
        Cubic,
        Close
      };

      struct Segment {
          Verb verb;
          math::Vec2 end{}, first{}, second{};
      };

      std::vector<Segment> segments;

      /// Start another contour.
      void moveTo(math::Vec2 p) {
        segments.push_back({Verb::Move, p});
      }

      /// Append a straight edge.
      void lineTo(math::Vec2 p) {
        segments.push_back({Verb::Line, p});
      }

      /// Append a cubic Bézier with two control points.
      void curveTo(math::Vec2 a, math::Vec2 b, math::Vec2 end) {
        segments.push_back({Verb::Cubic, end, a, b});
      }

      /// Join back to the contour origin.
      void close() {
        segments.push_back({Verb::Close});
      }
  };

  /// Shape color, logical stroke width and painting mode.
  struct Paint {
      Color color;
      float strokeWidth = 1;
      PaintStyle style = PaintStyle::Fill;
      Cap cap = Cap::Butt;
      Join join = Join::Miter;
      /// Alternating on and off lengths. Empty means solid.
      std::vector<double> dashes{};
      double dashOffset{};
      /// A gradient overrides color when supplied.
      std::variant<std::monostate, LinearGradient, RadialGradient> gradient{};
      float opacity = 1;
      Composite composite = Composite::Over;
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

  /// Retained vector geometry and brush.
  struct DrawPath {
      Path path;
      Paint paint;
  };

  /// Ellipse inscribed in the supplied bounds.
  struct DrawEllipse {
      core::Rect<float> rect;
      Paint paint;
  };

  /// Positioned visual run retaining its font for playback.
  struct DrawGlyphRun {
      text::GlyphRun run;
      math::Vec2 position{};
      Color color;
  };

  /// One value-owned recording operation.
  using DrawCommand = std::variant<Save,
    Restore,
    Translate,
    Transform,
    ClipRect,
    DrawRect,
    DrawGlyphRun,
    DrawPath,
    DrawEllipse,
    DrawImage>;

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

      /// Snapshot a path and brush.
      void drawPath(Path path, Paint paint) {
        record(DrawPath{std::move(path), std::move(paint)});
      }

      /// Stroke a segment regardless of the supplied fill mode.
      void drawLine(math::Vec2 a, math::Vec2 b, Paint paint) {
        Path path;
        path.moveTo(a);
        path.lineTo(b);
        paint.style = PaintStyle::Stroke;
        drawPath(std::move(path), std::move(paint));
      }

      /// Close and paint a polygon of at least three vertices.
      void drawPolygon(std::span<const math::Vec2> points, Paint paint) {
        if (points.size() < 3) {
          return;
        }
        Path path;
        path.moveTo(points.front());
        for (auto point : points.subspan(1)) {
          path.lineTo(point);
        }
        path.close();
        drawPath(std::move(path), std::move(paint));
      }

      /// Fill or stroke an ellipse.
      void drawEllipse(core::Rect<float> rect, Paint paint) {
        record(DrawEllipse{rect, std::move(paint)});
      }

      /// Fill or stroke a circle.
      void drawCircle(math::Vec2 center, float radius, Paint paint) {
        drawEllipse({center.x - radius, center.y - radius, 2 * radius, 2 * radius},
          std::move(paint));
      }

      /// Retain the source until the list is cleared. Skip missing or invalid crops.
      void drawImage(ImageResource image,
        core::Rect<int> source,
        core::Rect<float> destination,
        float opacity = 1,
        Filter filter = Filter::Bilinear) {
        auto [x, y, w, h] = source;
        if (!image || x < 0 || y < 0 || w <= 0 || h <= 0 || x > image->size().width - w
          || y > image->size().height - h
          || !(destination.width > 0 && destination.height > 0 && opacity > 0)) {
          return;
        }
        record(DrawImage{std::move(image), source, destination, std::min(opacity, 1.f), filter});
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
