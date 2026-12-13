#include <ladybyte/core/types.h>
#include "cairo_text.h"
#include <algorithm>
#include <cairo.h>
#include <cmath>
#include <cstring>
#include <fstream>
#include <ladybyte/core/memory/allocator.h>
#include <ladybyte/ui.h>
namespace ladybyte::ui {
	namespace {
		bool dimensions(int w, int h) {
			return w > 0 && h > 0 && w <= 32767 && h <= 32767 &&
				   w <= (1 << 26) / h;
		}
		void color(cairo_t *c, Color v) {
			cairo_set_source_rgba(c, v.r, v.g, v.b, v.a);
		}
	} // namespace
	struct Image::Impl {
		cairo_surface_t *surface;
		Impl(int w, int h) :
			surface(cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h)) {
		}
		~Impl() {
			cairo_surface_destroy(surface);
		}
	};
	Image::Image(int w, int h) {
		if (!dimensions(w, h))
			return;
		data = std::make_shared<Impl>(w, h);
		if (cairo_surface_status(data->surface))
			data.reset();
	}
	ImageData Image::pixels() const {
		if (!data)
			return {};
		auto s = data->surface;
		cairo_surface_flush(s);
		auto stride = cairo_image_surface_get_stride(s),
			 h		= cairo_image_surface_get_height(s);
		return {cairo_image_surface_get_width(s),
				h,
				stride,
				{reinterpret_cast<const core::Byte *>(
					 cairo_image_surface_get_data(s)),
				 core::Size(stride) * h}};
	}
	bool Image::savePng(const std::filesystem::path &path) const {
		if (!data)
			return false;
		std::ofstream out(path, std::ios::binary);
		return out &&
			   cairo_surface_write_to_png_stream(
				   data->surface,
				   [](void *ctx, const unsigned char *b, unsigned n) {
					   return static_cast<std::ofstream *>(ctx)->write(
								  reinterpret_cast<const char *>(b), n)
								  ? CAIRO_STATUS_SUCCESS
								  : CAIRO_STATUS_WRITE_ERROR;
				   },
				   &out) == CAIRO_STATUS_SUCCESS &&
			   out.flush();
	}
	Image ImageLoader::raw(ImageData p) {
		if (!p.valid())
			return {};
		Image out(p.width, p.height);
		if (!out)
			return {};
		auto s = out.data->surface;
		cairo_surface_flush(s);
		for (int y = 0; y < p.height; y++) {
			auto src = reinterpret_cast<const unsigned char *>(p.bytes.data() +
															   y * p.stride);
			auto dst = cairo_image_surface_get_data(s) +
					   y * cairo_image_surface_get_stride(s);
			if (p.format == ImageFormat::argb32Premultiplied)
				std::memcpy(dst, src, 4 * p.width);
			else
				for (int x = 0; x < p.width; x++, src += 4) {
					unsigned a = src[3];
					auto mul = [a](unsigned v) { return (v * a + 127) / 255; };
					uint32_t v = (a << 24) | (mul(src[0]) << 16) |
								 (mul(src[1]) << 8) | mul(src[2]);
					std::memcpy(dst + 4 * x, &v, 4);
				}
		}
		cairo_surface_mark_dirty(s);
		return out;
	}
	Image ImageLoader::png(core::ByteView b) {
		if (b.size() < 33 || b.size() > 64 << 20 ||
			std::memcmp(b.data(), "\x89PNG\r\n\x1a\n\0\0\0\rIHDR", 16))
			return {};
		auto read = [&](int i) {
			unsigned v = 0;
			for (int j = 0; j < 4; j++)
				v = v * 256 + unsigned(b[i + j]);
			return v;
		};
		int w = read(16), h = read(20);
		if (!dimensions(w, h))
			return {};
		auto s = cairo_image_surface_create_from_png_stream(
			[](void *ctx, unsigned char *out, unsigned n) {
				auto &bytes = *static_cast<core::ByteView *>(ctx);
				if (bytes.size() < n)
					return CAIRO_STATUS_READ_ERROR;
				std::memcpy(out, bytes.data(), n);
				bytes = bytes.subspan(n);
				return CAIRO_STATUS_SUCCESS;
			},
			&b);
		std::unique_ptr<cairo_surface_t, decltype(&cairo_surface_destroy)>
			guard(s, cairo_surface_destroy);
		if (cairo_surface_status(s))
			return {};
		Image image(w, h);
		if (!image)
			return {};
		auto c = cairo_create(image.data->surface);
		cairo_set_source_surface(c, s, 0, 0);
		cairo_paint(c);
		auto ok = !cairo_status(c);
		cairo_destroy(c);
		return ok ? image : Image{};
	}
	Image ImageLoader::file(const std::filesystem::path &path) const {
		std::ifstream in(path, std::ios::binary | std::ios::ate);
		auto		  n = in.tellg();
		if (!decode || n <= 0 || n > 64 << 20)
			return {};
		core::memory::System		memory;
		std::pmr::vector<core::Byte> bytes(core::Size(n), &memory);
		if (!in.seekg(0).read(reinterpret_cast<char *>(bytes.data()), n))
			return {};
		return decode(bytes);
	}
	Image ImageCache::load(const std::filesystem::path &path) {
		if (auto it = entries.find(path); it != entries.end())
			return it->second;
		auto image = ImageLoader{}.file(path);
		auto n	   = image.pixels().bytes.size();
		if (n && n <= budget) {
			while (used > budget - n || entries.size() >= 256) {
				used -= entries.begin()->second.pixels().bytes.size();
				entries.erase(entries.begin());
			}
			entries.emplace(path, image);
			used += n;
		}
		return image;
	}
	Image Image::scaled(int w, int h, Filter f) const {
		if (!data)
			return {};
		Image dst(w, h);
		if (!dst)
			return {};
		Painter p(dst);
		p.image(*this, {0, 0, core::f64(w), core::f64(h)}, 1, f);
		return p.valid() ? dst : Image{};
	}
	Image Image::cropped(int x, int y, int w, int h) const {
		auto src = pixels();
		if (x < 0 || y < 0 || w > src.width - x || h > src.height - y ||
			!dimensions(w, h))
			return {};
		Image dst(w, h);
		if (!dst)
			return {};
		Painter p(dst);
		p.image(*this, {-core::f64(x), -core::f64(y), core::f64(src.width),
						core::f64(src.height)});
		return p.valid() ? dst : Image{};
	}
	Path &Path::move(Point p) {
		commands.push_back({'m', p});
		return *this;
	}
	Path &Path::line(Point p) {
		commands.push_back({'l', p});
		return *this;
	}
	Path &Path::curve(Point a, Point b, Point c) {
		commands.push_back({'c', a, b, c});
		return *this;
	}
	Path &Path::close() {
		commands.push_back({'z'});
		return *this;
	}
	Path &Path::rectangle(Rect box, core::f64 radius) {
		auto [x, y, w, h] = box;
		if (w <= 0 || h <= 0)
			return *this;
		core::f64 r = std::clamp(radius, 0., std::min(w, h) / 2),
			   k = r * .5522847498, R = x + w, B = y + h;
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
	Path &Path::ellipse(Rect b) {
		core::f64 w = b.width / 2, h = b.height / 2, x = b.x + w, y = b.y + h,
			   u = w * .5522847498, v = h * .5522847498;
		return move({x + w, y})
			.curve({x + w, y + v}, {x + u, y + h}, {x, y + h})
			.curve({x - u, y + h}, {x - w, y + v}, {x - w, y})
			.curve({x - w, y - v}, {x - u, y - h}, {x, y - h})
			.curve({x + u, y - h}, {x + w, y - v}, {x + w, y})
			.close();
	}
	struct Painter::Impl {
		cairo_t *c;
		explicit Impl(cairo_surface_t *s) : c(cairo_create(s)) {
		}
		~Impl() {
			cairo_destroy(c);
		}
	};
	Painter::Painter(const Surface &s) :
		impl(std::make_unique<Impl>(s.data ? s.data->surface : nullptr)) {
	}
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
		cairo_set_antialias(impl->c, on ? CAIRO_ANTIALIAS_DEFAULT
										: CAIRO_ANTIALIAS_NONE);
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
	void Painter::path(const Path &p, const Brush &b) {
		auto c = impl->c;
		cairo_new_path(c);
		for (auto [kind, a, d, e]: p.commands)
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
		if (auto g = b.gradient) {
			auto pattern = cairo_pattern_create_linear(g->from.x, g->from.y,
													   g->to.x, g->to.y);
			auto stop	 = [&](core::f64 pos, Color v) {
				cairo_pattern_add_color_stop_rgba(pattern, pos, v.r, v.g, v.b,
												  v.a);
			};
			stop(0, b.color);
			stop(1, g->end);
			cairo_set_source(c, pattern);
			cairo_pattern_destroy(pattern);
		} else
			color(c, b.color);
	}
	void Painter::fill(const Path &p, const Brush &b) {
		path(p, b);
		cairo_fill(impl->c);
	}
	void Painter::stroke(const Path &p, const Pen &pen) {
		path(p, pen.brush);
		cairo_set_line_width(impl->c, pen.width);
		cairo_stroke(impl->c);
	}
	void Painter::image(const Image &i, Rect r, core::f64 opacity, Filter f) {
		if (!i || r.width <= 0 || r.height <= 0)
			return;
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
		cairo_pattern_set_filter(pattern, f == Filter::nearest
											  ? CAIRO_FILTER_NEAREST
											  : CAIRO_FILTER_BILINEAR);
		cairo_paint_with_alpha(c, std::clamp(opacity, 0., 1.));
		restore();
	}
	void Painter::text(const TextLayout &layout, Point origin) {
		ladybyte::text::detail::CairoText::draw(impl->c, layout, origin.x,
												origin.y);
	}
} // namespace ladybyte::ui
