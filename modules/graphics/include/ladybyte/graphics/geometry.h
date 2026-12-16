/// @file
#pragma once

namespace ladybyte::graphics {
	/// @brief Two-dimensional position or displacement in caller-defined units.
	struct Point {
		/// @brief Horizontal component.
		double x{};
		/// @brief Vertical component.
		double y{};
	};

	/// @brief Extent in logical units.
	struct Size {
		/// @brief Horizontal extent.
		double width{};
		/// @brief Vertical extent.
		double height{};
	};

	/// @brief Axis-aligned bounds with an origin at the top left.
	struct Rect {
		/// @brief Left edge.
		double x{};
		/// @brief Top edge.
		double y{};
		/// @brief Horizontal extent.
		double width{};
		/// @brief Vertical extent.
		double height{};

		/// @brief Test inclusion, excluding the right and bottom edges.
		bool contains(Point p) const {
			return p.x >= x && p.y >= y && p.x < x + width && p.y < y + height;
		}
	};

	/// @brief Affine matrix mapping (u,v) to (xx*u + xy*v + x, yx*u + yy*v +
	/// y).
	struct Transform {
		/// @brief Horizontal contribution of the first axis.
		double xx = 1;
		/// @brief Vertical contribution of the first axis.
		double yx{};
		/// @brief Horizontal contribution of the second axis.
		double xy{};
		/// @brief Vertical contribution of the second axis.
		double yy = 1;
		/// @brief Horizontal translation.
		double x{};
		/// @brief Vertical translation.
		double y{};
	};
}  // namespace ladybyte::graphics
