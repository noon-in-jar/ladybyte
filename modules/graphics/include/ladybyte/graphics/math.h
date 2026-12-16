/// @file
/// @brief Conversions between graphics geometry and the optional Math module.
#pragma once

#include <ladybyte/graphics/geometry.h>
#include <ladybyte/math/matrix.h>

namespace ladybyte::graphics {
	[[nodiscard]] constexpr math::DVec2 to_vector(Point point) noexcept {
		return {point.x, point.y};
	}

	[[nodiscard]] constexpr Point to_point(math::DVec2 vector) noexcept {
		return {vector.x(), vector.y()};
	}

	/// @brief Represent an affine transform as a homogeneous column matrix.
	[[nodiscard]] constexpr math::DMat3 to_matrix(Transform transform) noexcept {
		return math::DMat3({math::DVec3{transform.xx, transform.yx, 0.0},
		                    math::DVec3{transform.xy, transform.yy, 0.0},
		                    math::DVec3{transform.x, transform.y, 1.0}});
	}
}  // namespace ladybyte::graphics
