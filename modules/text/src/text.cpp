#include "cairo_text.h"

#include <ladybyte/core/types.h>

#include <algorithm>
#include <cmath>
#include <deque>

#include <pango/pangocairo.h>
#include <pango/pangofc-fontmap.h>

namespace ladybyte::text {
	namespace {
		struct Fonts {
			FcConfig* config =
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__) || defined(LADYBYTE_TEXT_BUNDLED)
			    FcConfigCreate();
#else
			    FcInitLoadConfigAndFonts();
#endif
			PangoFontMap* map = pango_cairo_font_map_new_for_font_type(CAIRO_FONT_TYPE_FT);
			unsigned revision{};

			Fonts() {
				if (!config) {
					config = FcConfigCreate();
				}
				if (map && config) {
					pango_fc_font_map_set_config(PANGO_FC_FONT_MAP(map), config);
				}
			}

			~Fonts() {
				if (map) {
					g_object_unref(map);
				}
				if (config) {
					FcConfigDestroy(config);
				}
			}
		};

		Fonts& fonts() {
			static Fonts f;
			return f;
		}

		bool utf8(std::string_view s) {
			return s.empty() || g_utf8_validate(s.data(), s.size(), nullptr);
		}
	}  // namespace

	void FontManager::refresh() {
		auto& f = fonts();
		++f.revision;
		if (f.map) {
			pango_fc_font_map_config_changed(PANGO_FC_FONT_MAP(f.map));
		}
	}

	bool FontManager::add(const std::filesystem::path& path) {
		auto& f = fonts();
		if (!f.map || !f.config ||
		    !FcConfigAppFontAddFile(f.config,
		                            reinterpret_cast<const FcChar8*>(path.u8string().c_str()))) {
			return false;
		}
		refresh();
		return true;
	}

	std::vector<std::string> FontManager::families() {
		std::vector<std::string> result;
		if (!fonts().map) {
			return result;
		}
		PangoFontFamily** list{};
		int n{};
		pango_font_map_list_families(fonts().map, &list, &n);
		for (int i = 0; i < n; ++i) {
			result.emplace_back(pango_font_family_get_name(list[i]));
		}
		g_free(list);
		return result;
	}

	struct TextLayout::Impl {
		PangoLayout* layout{};
		TextStyle style;
		std::string text;
		core::f64 width{};
		unsigned revision{};

		~Impl() {
			if (layout) {
				g_object_unref(layout);
			}
		}
	};

	TextLayout::TextLayout(std::string_view text, TextStyle style, core::f64 width) {
		auto& f = fonts();
		auto& font = style.font;
		if (!f.map || text.size() > 65536 || !utf8(text) || font.family.size() > 1024 ||
		    !utf8(font.family) || !(font.size > 0 && font.size <= 1024) || !std::isfinite(width)) {
			return;
		}
		static std::deque<std::shared_ptr<Impl>> cache;
		if (!cache.empty() && cache.front()->revision != f.revision) {
			cache.clear();
		}
		for (auto& entry : cache) {
			auto& s = entry->style;
			if (entry->text == text && entry->width == width && s.font == font &&
			    s.wrap == style.wrap && s.ellipsis == style.ellipsis &&
			    s.alignment == style.alignment && s.color.r == style.color.r &&
			    s.color.g == style.color.g && s.color.b == style.color.b &&
			    s.color.a == style.color.a) {
				data = entry;
				return;
			}
		}
		data = std::make_shared<Impl>();
		data->style = style;
		data->text = text;
		data->width = width;
		data->revision = f.revision;
		auto ctx = pango_font_map_create_context(f.map);
		auto options = cairo_font_options_create();
		cairo_font_options_set_hint_metrics(options, CAIRO_HINT_METRICS_OFF);
		pango_cairo_context_set_font_options(ctx, options);
		cairo_font_options_destroy(options);
		auto l = data->layout = pango_layout_new(ctx);
		g_object_unref(ctx);
		auto d = pango_font_description_new();
		pango_font_description_set_family(d, font.family.c_str());
		pango_font_description_set_absolute_size(d, font.size * PANGO_SCALE);
		pango_font_description_set_weight(d, PangoWeight(std::clamp(font.weight, 100, 1000)));
		if (font.italic) {
			pango_font_description_set_style(d, PANGO_STYLE_ITALIC);
		}
		pango_layout_set_font_description(l, d);
		pango_font_description_free(d);
		pango_layout_set_text(l, data->text.c_str(), int(text.size()));
		if (width >= 0 && (style.wrap || style.ellipsis)) {
			pango_layout_set_width(l, int(std::min(width, 1000000.) * PANGO_SCALE));
		}
		pango_layout_set_wrap(l, PANGO_WRAP_WORD_CHAR);
		if (style.ellipsis) {
			pango_layout_set_ellipsize(l, PANGO_ELLIPSIZE_END);
		}
		pango_layout_set_alignment(l,
		                           style.alignment == Alignment::center ? PANGO_ALIGN_CENTER
		                           : style.alignment == Alignment::end  ? PANGO_ALIGN_RIGHT
		                                                                : PANGO_ALIGN_LEFT);
		if (text.size() <= 4096) {
			cache.push_back(data);
			if (cache.size() > 64) {
				cache.pop_front();
			}
		}
	}

	TextMetrics TextLayout::metrics() const {
		if (!data) {
			return {};
		}
		int w, h;
		auto l = data->layout;
		pango_layout_get_size(l, &w, &h);
		int glyphs = 0;
		for (auto line = pango_layout_get_lines_readonly(l); line; line = line->next) {
			for (auto run = static_cast<PangoLayoutLine*>(line->data)->runs; run; run = run->next) {
				glyphs += static_cast<PangoGlyphItem*>(run->data)->glyphs->num_glyphs;
			}
		}
		return {core::f64(w) / PANGO_SCALE,
		        core::f64(h) / PANGO_SCALE,
		        core::f64(pango_layout_get_baseline(l)) / PANGO_SCALE,
		        pango_layout_get_line_count(l),
		        glyphs,
		        pango_layout_get_unknown_glyphs_count(l)};
	}

	FontMetrics Font::metrics() const {
		auto m = TextLayout("Mg", {description}).metrics();
		return {m.baseline, m.height - m.baseline};
	}

	void detail::CairoText::draw(cairo_t* c, const TextLayout& t, core::f64 x, core::f64 y) {
		if (!t.data) {
			return;
		}
		auto& d = *t.data;
		if (d.width >= 0 && !d.style.wrap && !d.style.ellipsis) {
			auto spare = d.width - t.metrics().width;
			if (d.style.alignment == Alignment::center) {
				x += spare / 2;
			}
			if (d.style.alignment == Alignment::end) {
				x += spare;
			}
		}
		cairo_save(c);
		auto ink = d.style.color;
		cairo_set_source_rgba(c, ink.r, ink.g, ink.b, ink.a);
		cairo_move_to(c, x, y);
		pango_cairo_show_layout(c, d.layout);
		cairo_new_path(c);
		cairo_restore(c);
	}
}  // namespace ladybyte::text
