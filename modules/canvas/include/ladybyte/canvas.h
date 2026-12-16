/// @file
/// @brief Offscreen CPU raster surfaces and immediate drawing.
#pragma once

#include <ladybyte/core/types.h>
#include <ladybyte/graphics/geometry.h>
#include <ladybyte/image/encode_options.h>
#include <ladybyte/image/image_view.h>
#include <ladybyte/text.h>

#include <filesystem>
#include <memory>
#include <optional>
#include <vector>

namespace ladybyte::canvas {
	using graphics::Color;
	using graphics::Point;
	using graphics::Rect;
	using graphics::Transform;

	/// @brief Linear transition from the brush color to a second color.
	struct Gradient {
		/// @brief Start of the gradient axis.
		Point from;
		/// @brief End of the gradient axis.
		Point to;
		/// @brief Color at the end of the gradient.
		Color end;
	};

	/// @brief Paint source for fills and strokes.
	struct Brush {
		/// @brief Solid color or initial gradient stop.
		Color color;
		/// @brief Optional pair of endpoints and final color.
		std::optional<Gradient> gradient{};

		/// @brief Create a solid brush.
		Brush(Color c)
		    : color(c) {}

		/// @brief Interpolate from c along the gradient axis.
		Brush(Color c, Gradient g)
		    : color(c),
		      gradient(g) {}
	};

	/// @brief Stroke style for a path outline.
	struct Pen {
		/// @brief Color or gradient applied along the stroke.
		Brush brush;
		/// @brief Line thickness in user coordinates.
		core::f64 width = 1;
	};
	/// @brief Sample the closest pixel or blend neighboring pixels when
	/// resizing.
	enum class Filter {
		/// @brief Sample the closest source pixel.
		nearest,
		/// @brief Blend the four surrounding source pixels.
		bilinear
	};

	/// @brief Shared CPU pixel storage. Painting through one copy changes every
	/// alias.
	class Surface {
		struct Impl;
		std::shared_ptr<Impl> data;
		friend class Painter;

	public:
		/// @brief Construct an empty image.
		Surface() = default;
		/// @brief Allocate transparent pixels. Invalid dimensions produce an
		/// empty image.
		Surface(int width, int height);

		/// @brief Return whether the image owns usable pixel storage.
		explicit operator bool() const {
			return bool(data);
		}

		/// @brief Borrow native premultiplied pixels until the last owning
		/// image is released.
		graphics::PixelBuffer pixels() const;
		/// @brief Borrow top-left native premultiplied pixels. Keep an owning
		/// surface alive and finish painting before reading the view.
		image::ImageView imageView() const;
		/// @brief Copy source pixels into an independent drawing surface.
		static core::Result<Surface, image::ImageError> fromImage(image::ImageView);
		/// @brief Encode the surface with the supplied Image codec options.
		core::Result<void, image::ImageError> save(const std::filesystem::path&,
		                                           const image::EncodeOptions& = {}) const;
		/// @brief Encode as PNG, replacing the destination. Return false on
		/// write failure.
		bool savePng(const std::filesystem::path&) const;
		/// @brief Create a resampled copy at the requested pixel width and
		/// height.
		Surface scaled(int, int, Filter = Filter::bilinear) const;
		/// @brief Copy a pixel rectangle. Return an empty image if any edge
		/// lies outside.
		Surface cropped(int x, int y, int width, int height) const;
	};

	/// @brief Ordered drawing commands. Each operation appends to this path and
	/// returns it.
	class Path {
		friend class Painter;

		struct Command {
			char kind;
			Point a, b, c;
		};

		std::vector<Command> commands;

	public:
		/// @brief Begin a new contour at the point.
		Path& move(Point);
		/// @brief Append a straight segment to the point.
		Path& line(Point);
		/// @brief Append a cubic Bézier segment given two control points and an
		/// endpoint.
		Path& curve(Point, Point, Point);
		/// @brief Join the current contour to its starting point.
		Path& close();
		/// @brief Add a closed rectangle with corner radius limited to half the
		/// shorter side.
		Path& rectangle(Rect, core::f64 radius = 0);
		/// @brief Add a closed ellipse inscribed in the rectangle.
		Path& ellipse(Rect);
	};

	/// @brief Immediate drawing context that retains its target pixel storage.
	class Painter {
		struct Impl;
		std::unique_ptr<Impl> impl;
		void path(const Path&, const Brush&);

	public:
		/// @brief Begin drawing into the shared surface without clearing it.
		explicit Painter(const Surface&);
		/// @brief Release the drawing context and its reference to the target.
		~Painter();
		/// @brief Check whether the context was created and remains free of
		/// drawing errors.
		bool valid() const;
		/// @brief Push the current transform, clip and drawing settings.
		void save();
		/// @brief Pop a matching save(). An unmatched restore invalidates the
		/// context.
		void restore();
		/// @brief Intersect the current clip with a rectangle in user
		/// coordinates.
		void clip(Rect);
		/// @brief Offset the origin along the x and y axes.
		void translate(core::f64, core::f64);
		/// @brief Multiply horizontal and vertical units by the supplied
		/// factors.
		void scale(core::f64, core::f64);
		/// @brief Rotate the coordinate system about its origin by an angle in
		/// radians.
		void rotate(core::f64);
		/// @brief Concatenate an affine matrix with the current transform.
		void transform(Transform);
		/// @brief Enable default edge smoothing or disable it for hard edges.
		void antialias(bool);
		/// @brief Replace pixels inside the current clip, including their
		/// alpha.
		void clear(Color);
		/// @brief Paint the path interior with the supplied brush.
		void fill(const Path&, const Brush&);
		/// @brief Draw the path outline with the supplied pen.
		void stroke(const Path&, const Pen&);
		/// @brief Resample the full image into the destination and composite
		/// with opacity clamped to [0, 1].
		void image(const Surface&, Rect, core::f64 opacity = 1, Filter = Filter::bilinear);
		/// @brief Draw the layout at the given top-left origin using its text
		/// style.
		void text(const text::TextLayout&, Point);
	};
}  // namespace ladybyte::canvas
