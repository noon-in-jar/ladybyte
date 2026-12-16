#pragma once

#include <ladybyte/math/quaternion.h>

#include <optional>

namespace ladybyte::math {

	struct Transform2D {
		Vec2 translation{};
		Radians rotation{};
		Vec2 scale{1.0F};

		LADYBYTE_MATH_API Mat3 toMatrix() const noexcept;
	};

	struct Transform3D {
		Vec3 translation{};
		Quat rotation{};
		Vec3 scale{1.0F};

		LADYBYTE_MATH_API Mat4 toMatrix() const noexcept;
	};

	// Matrices retain shear introduced by composition or inverse of nonuniform
	// TRS.
	LADYBYTE_MATH_API Mat3 compose(const Transform2D& a, const Transform2D& b) noexcept;
	LADYBYTE_MATH_API Mat4 compose(const Transform3D& a, const Transform3D& b) noexcept;
	LADYBYTE_MATH_API std::optional<Mat3> tryInverse(const Transform2D& transform,
	                                                 float tolerance = 8.0F * Epsilon<>) noexcept;
	LADYBYTE_MATH_API std::optional<Mat4> tryInverse(const Transform3D& transform,
	                                                 float tolerance = 8.0F * Epsilon<>) noexcept;
	LADYBYTE_MATH_API Vec2 transformPoint(const Transform2D& transform, Vec2 point) noexcept;
	LADYBYTE_MATH_API Vec3 transformPoint(const Transform3D& transform, Vec3 point) noexcept;
	LADYBYTE_MATH_API Vec2 transformDirection(const Transform2D& transform,
	                                          Vec2 direction) noexcept;
	LADYBYTE_MATH_API Vec3 transformDirection(const Transform3D& transform,
	                                          Vec3 direction) noexcept;

}  // namespace ladybyte::math
