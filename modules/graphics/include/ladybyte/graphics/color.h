/// @file
#pragma once

namespace ladybyte::graphics {
	/// @brief Straight red, green, blue and opacity channels in the range [0,
	/// 1].
	struct Color {
		/// @brief Red intensity.
		double r{};
		/// @brief Green intensity.
		double g{};
		/// @brief Blue intensity.
		double b{};
		/// @brief Opacity, initially opaque.
		double a = 1;
	};
}  // namespace ladybyte::graphics
