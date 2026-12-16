#include "cairo_text.h"

#include <ladybyte/canvas.h>
#include <ladybyte/image/image_encoder.h>
#include <ladybyte/image/image_operations.h>

#include <algorithm>
#include <bit>
#include <cmath>

#include <cairo.h>

namespace ladybyte::canvas {
	namespace {
		bool dimensions(int w, int h) {
			return w > 0 && h > 0 && w <= 32767 && h <= 32767 && w <= (1 << 26) / h;
		}

		image::ImageInfo imageInfo(graphics::PixelLayout layout) {
			return {layout.width,
			        layout.height,
			        layout.format,
			        image::ChannelModel::RGBA,
			        layout.color_space,
			        layout.alpha_mode,
			        layout.origin};
		}

		void color(cairo_t* c, Color v) {
			cairo_set_source_rgba(c, v.r, v.g, v.b, v.a);
		}
	}  // namespace

	struct Surface::Impl {
		cairo_surface_t* surface;

		Impl(int w, int h)
		    : surface(cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h)) {}

		~Impl() {
			cairo_surface_destroy(surface);
		}
	};

	Surface::Surface(int w, int h) {
		if (!dimensions(w, h)) {
			return;
		}
		data = std::make_shared<Impl>(w, h);
		if (cairo_surface_status(data->surface)) {
			data.reset();
		}
	}

	graphics::PixelBuffer Surface::pixels() const {
		if (!data) {
			return {};
		}
		const auto surface = data->surface;
		cairo_surface_flush(surface);
		const auto width = static_cast<std::uint32_t>(cairo_image_surface_get_width(surface));
		const auto height = static_cast<std::uint32_t>(cairo_image_surface_get_height(surface));
		const auto stride = static_cast<std::size_t>(cairo_image_surface_get_stride(surface));
		constexpr auto format = std::endian::native == std::endian::little
		                            ? graphics::PixelFormat::BGRA8
		                            : graphics::PixelFormat::ARGB8;
		return {{width,
		         height,
		         stride,
		         format,
		         graphics::ColorSpace::SRGB,
		         graphics::AlphaMode::Premultiplied,
		         graphics::Origin::TopLeft},
		        {reinterpret_cast<const std::byte*>(cairo_image_surface_get_data(surface)),
		         stride * height}};
	}

	image::ImageView Surface::imageView() const {
		if (!data) {
			return {};
		}
		const auto buffer = pixels();
		return *image::ImageView::create(
		    buffer.bytes, imageInfo(buffer.layout), buffer.layout.stride);
	}

	core::Result<Surface, image::ImageError> Surface::fromImage(image::ImageView source) {
		using image::ImageError;
		if (!source) {
			return std::unexpected(ImageError::InvalidImage);
		}
		if (source.width() > 32767 || source.height() > 32767 ||
		    !dimensions(static_cast<int>(source.width()), static_cast<int>(source.height()))) {
			return std::unexpected(ImageError::DimensionLimitExceeded);
		}
		try {
			Surface out(static_cast<int>(source.width()), static_cast<int>(source.height()));
			if (!out) {
				return std::unexpected(ImageError::OutOfMemory);
			}
			const auto surface = out.data->surface;
			const auto buffer = out.pixels();
			auto info = imageInfo(buffer.layout);
			if (source.color_space() == image::ColorSpace::Unknown) {
				info.color_space = image::ColorSpace::Unknown;
			}
			auto destination = image::MutableImageView::create(
			    {reinterpret_cast<std::byte*>(cairo_image_surface_get_data(surface)),
				 buffer.bytes.size()},
			    info,
			    buffer.layout.stride);
			if (!destination) {
				return std::unexpected(destination.error());
			}
			if (auto converted = image::convert(source, *destination); !converted) {
				return std::unexpected(converted.error());
			}
			cairo_surface_mark_dirty(surface);
			return out;
		} catch (const std::bad_alloc&) {
			return std::unexpected(ImageError::OutOfMemory);
		}
	}

	core::Result<void, image::ImageError> Surface::save(const std::filesystem::path& path,
	                                                    const image::EncodeOptions& options) const {
		return image::ImageEncoder::save(path, imageView(), options);
	}

	bool Surface::savePng(const std::filesystem::path& path) const {
		return bool(save(path));
	}

	Surface Surface::scaled(int w, int h, Filter f) const {
		if (!data) {
			return {};
		}
		Surface dst(w, h);
		if (!dst) {
			return {};
		}
		Painter p(dst);
		p.image(*this, {0, 0, core::f64(w), core::f64(h)}, 1, f);
		return p.valid() ? dst : Surface{};
	}

	Surface Surface::cropped(int x, int y, int w, int h) const {
		const auto layout = pixels().layout;
		const auto width = static_cast<int>(layout.width);
		const auto height = static_cast<int>(layout.height);
		if (x < 0 || y < 0 || w > width - x || h > height - y || !dimensions(w, h)) {
			return {};
		}
		Surface dst(w, h);
		if (!dst) {
			return {};
		}
		Painter p(dst);
		p.image(*this, {-core::f64(x), -core::f64(y), core::f64(width), core::f64(height)});
		return p.valid() ? dst : Surface{};
	}

	Path& Path::move(Point p) {
		commands.push_back({'m', p});
		return *this;
	}

	Path& Path::line(Point p) {
		commands.push_back({'l', p});
		return *this;
	}

	Path& Path::curve(Point a, Point b, Point c) {
		commands.push_back({'c', a, b, c});
		return *this;
	}

	Path& Path::close() {
		commands.push_back({'z'});
		return *this;
	}

	Path& Path::rectangle(Rect box, core::f64 radius) {
		auto [x, y, w, h] = box;
		if (w <= 0 || h <= 0) {
			return *this;
		}
		core::f64 r = std::clamp(radius, 0., std::min(w, h) / 2), k = r * .5522847498, R = x + w,
		          B = y + h;
		return move({x + r, y})
		    .line({R - r, y})
		    .curve({R - r + k, y}, {R, y + r - k}, {R, y + r})
		    .line({R, B - r})
		    .curve({R, B - r + k}, {R - r + k, B}, {R - r, B})
		    .line({x + r, B})
		    .curve({x + r - k, B}, {x, B - r + k}, {x, B - r})
		    .line({x, y + r})
		    .curve({x, y + r - k}, {x + r - k, y}, {x + r, y})
		    .close();
	}

	Path& Path::ellipse(Rect b) {
		core::f64 w = b.width / 2, h = b.height / 2, x = b.x + w, y = b.y + h, u = w * .5522847498,
		          v = h * .5522847498;
		return move({x + w, y})
		    .curve({x + w, y + v}, {x + u, y + h}, {x, y + h})
		    .curve({x - u, y + h}, {x - w, y + v}, {x - w, y})
		    .curve({x - w, y - v}, {x - u, y - h}, {x, y - h})
		    .curve({x + u, y - h}, {x + w, y - v}, {x + w, y})
		    .close();
	}

	struct Painter::Impl {
		cairo_t* c;

		explicit Impl(cairo_surface_t* s)
		    : c(cairo_create(s)) {}

		~Impl() {
			cairo_destroy(c);
		}
	};

	Painter::Painter(const Surface& s)
	    : impl(std::make_unique<Impl>(s.data ? s.data->surface : nullptr)) {}

	Painter::~Painter() = default;

	bool Painter::valid() const {
		return !cairo_status(impl->c);
	}

	void Painter::save() {
		cairo_save(impl->c);
	}

	void Painter::restore() {
		cairo_restore(impl->c);
	}

	void Painter::translate(core::f64 x, core::f64 y) {
		cairo_translate(impl->c, x, y);
	}

	void Painter::scale(core::f64 x, core::f64 y) {
		cairo_scale(impl->c, x, y);
	}

	void Painter::rotate(core::f64 a) {
		cairo_rotate(impl->c, a);
	}

	void Painter::transform(Transform t) {
		cairo_matrix_t m{t.xx, t.yx, t.xy, t.yy, t.x, t.y};
		cairo_transform(impl->c, &m);
	}

	void Painter::antialias(bool on) {
		cairo_set_antialias(impl->c, on ? CAIRO_ANTIALIAS_DEFAULT : CAIRO_ANTIALIAS_NONE);
	}

	void Painter::clip(Rect r) {
		cairo_rectangle(impl->c, r.x, r.y, r.width, r.height);
		cairo_clip(impl->c);
	}

	void Painter::clear(Color v) {
		save();
		cairo_set_operator(impl->c, CAIRO_OPERATOR_SOURCE);
		color(impl->c, v);
		cairo_paint(impl->c);
		restore();
	}

	void Painter::path(const Path& p, const Brush& b) {
		auto c = impl->c;
		cairo_new_path(c);
		for (auto [kind, a, d, e] : p.commands) {
			switch (kind) {
				case 'm':
					cairo_move_to(c, a.x, a.y);
					break;
				case 'l':
					cairo_line_to(c, a.x, a.y);
					break;
				case 'c':
					cairo_curve_to(c, a.x, a.y, d.x, d.y, e.x, e.y);
					break;
				default:
					cairo_close_path(c);
			}
		}
		if (auto g = b.gradient) {
			auto pattern = cairo_pattern_create_linear(g->from.x, g->from.y, g->to.x, g->to.y);
			auto stop = [&](core::f64 pos, Color v) {
				cairo_pattern_add_color_stop_rgba(pattern, pos, v.r, v.g, v.b, v.a);
			};
			stop(0, b.color);
			stop(1, g->end);
			cairo_set_source(c, pattern);
			cairo_pattern_destroy(pattern);
		} else {
			color(c, b.color);
		}
	}

	void Painter::fill(const Path& p, const Brush& b) {
		path(p, b);
		cairo_fill(impl->c);
	}

	void Painter::stroke(const Path& p, const Pen& pen) {
		path(p, pen.brush);
		cairo_set_line_width(impl->c, pen.width);
		cairo_stroke(impl->c);
	}

	void Painter::image(const Surface& i, Rect r, core::f64 opacity, Filter f) {
		if (!i || r.width <= 0 || r.height <= 0) {
			return;
		}
		auto c = impl->c;
		auto s = i.data->surface;
		save();
		clip(r);
		translate(r.x, r.y);
		scale(r.width / cairo_image_surface_get_width(s),
		      r.height / cairo_image_surface_get_height(s));
		cairo_set_source_surface(c, s, 0, 0);
		auto pattern = cairo_get_source(c);
		cairo_pattern_set_extend(pattern, CAIRO_EXTEND_PAD);
		cairo_pattern_set_filter(
		    pattern, f == Filter::nearest ? CAIRO_FILTER_NEAREST : CAIRO_FILTER_BILINEAR);
		cairo_paint_with_alpha(c, std::clamp(opacity, 0., 1.));
		restore();
	}

	void Painter::text(const text::TextLayout& layout, Point origin) {
		ladybyte::text::detail::CairoText::draw(impl->c, layout, origin.x, origin.y);
	}
}  // namespace ladybyte::canvas
