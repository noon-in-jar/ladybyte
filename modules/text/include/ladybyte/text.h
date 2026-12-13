/// @file
/// @brief Font matching, shaping and logical text measurements.
#pragma once
#include <ladybyte/core/types.h>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

/// @brief Typography services. Use font management and layout on one thread.
namespace ladybyte::text {
	namespace detail {
		struct CairoText;
	}
	/// @brief Straight red, green, blue and opacity channels in the range [0,
	/// 1].
	struct Color {
		/// @brief Red intensity.
		core::f64 r{};
		/// @brief Green intensity.
		core::f64 g{};
		/// @brief Blue intensity.
		core::f64 b{};
		/// @brief Opacity, initially opaque.
		core::f64 a = 1;
	};
	/// @brief Placement along an axis, with stretch filling the available
	/// layout slot.
	enum class Alignment {
		/// @brief Align to the leading edge.
		start,
		/// @brief Center in the available space.
		center,
		/// @brief Align to the trailing edge.
		end,
		/// @brief Expand widget bounds to fill the slot.
		stretch
	};
	/// @brief Family and style preferences used during font matching.
	struct FontDescription {
		/// @brief UTF-8 family name or comma-separated fallback list.
		std::string family = "sans";
		/// @brief Absolute font size in logical units.
		core::f64 size = 16;
		/// @brief Requested weight, with 400 for regular and 700 for bold.
		int weight = 400;
		/// @brief Request an italic face.
		bool italic{};
		/// @brief Compare all requested font properties.
		bool operator==(const FontDescription &) const = default;
	};
	/// @brief Vertical measurements of the sample text Mg in logical units.
	struct FontMetrics {
		/// @brief Distance from the top to the baseline.
		core::f64 ascent{};
		/// @brief Distance below the baseline.
		core::f64 descent{};
	};
	/// @brief A font request resolved by the current font manager.
	struct Font {
		/// @brief Family and style to measure.
		FontDescription description;
		/// @brief Measure the sample line above and below its baseline.
		FontMetrics metrics() const;
	};
	/// @brief Manage fonts shared by layouts on the calling thread.
	struct FontManager {
		/// @brief Register a font file and refresh matching. Return false if
		/// registration fails.
		static bool add(const std::filesystem::path &);
		/// @brief List family names visible to the current font backend.
		static std::vector<std::string> families();
		/// @brief Notify the font backend of changes and invalidate future
		/// layout cache lookups.
		static void refresh();
	};
	/// @brief Font, ink and line layout options.
	struct TextStyle {
		/// @brief Requested family, size, weight and slant.
		FontDescription font;
		/// @brief Text ink color.
		Color color{};
		/// @brief Horizontal placement within a constrained line.
		Alignment alignment{};
		/// @brief Break long lines at word or character boundaries.
		bool wrap{};
		/// @brief Mark omitted text with a trailing ellipsis.
		bool ellipsis{};
	};
	/// @brief Measurements of shaped text in logical units and glyph counts.
	struct TextMetrics {
		/// @brief Logical width of the layout.
		core::f64 width{};
		/// @brief Combined line height.
		core::f64 height{};
		/// @brief First baseline measured from the top.
		core::f64 baseline{};
		/// @brief Number of laid out lines.
		int lines{};
		/// @brief Shaped glyph count across all runs.
		int glyphs{};
		/// @brief Number of unresolved glyphs.
		int missing{};
	};
	/// @brief Shared snapshot of shaped UTF-8 text with bidirectional layout
	/// and fallback.
	class TextLayout {
		struct Impl;
		std::shared_ptr<Impl> data;
		friend struct detail::CairoText;

	  public:
		/// @brief Copy and shape up to 65536 bytes. A negative width leaves
		/// lines unconstrained. Malformed UTF-8 produces an empty layout.
		TextLayout(std::string_view, TextStyle = {}, core::f64 width = -1);
		/// @brief Return logical extents and shaping counts, or zeroes for an
		/// empty layout.
		TextMetrics metrics() const;
		/// @brief Return whether layout creation succeeded, even if some glyphs
		/// are missing.
		explicit operator bool() const {
			return bool(data);
		}
	};
} // namespace ladybyte::text
