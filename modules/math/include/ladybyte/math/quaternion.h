#pragma once

#include <ladybyte/math/matrix.h>

namespace ladybyte::math {

	// Stored in (x, y, z, w) order, with w the scalar component.
	// Right-handed active rotation. In a * b, b acts first.
	template <Real T>
	struct Quaternion {
		T x{};
		T y{};
		T z{};
		T w{1};

		constexpr bool operator==(const Quaternion&) const noexcept = default;

		static constexpr Quaternion identity() noexcept {
			return {};
		}

		static LADYBYTE_MATH_API Quaternion fromAxisAngle(Vector<T, 3> axis,
		                                                  BasicRadians<T> angle) noexcept;
		// Fixed axes, X then Y then Z (equivalently qZ * qY * qX).
		static LADYBYTE_MATH_API Quaternion fromEulerXYZ(BasicRadians<T> x,
		                                                 BasicRadians<T> y,
		                                                 BasicRadians<T> z) noexcept;
		// Input is a proper orthonormal rotation matrix.
		static LADYBYTE_MATH_API Quaternion fromMatrix(const Matrix<T, 3>& rotation) noexcept;
		static LADYBYTE_MATH_API Quaternion fromDirections(Vector<T, 3> from,
		                                                   Vector<T, 3> to) noexcept;

		LADYBYTE_MATH_API Matrix<T, 3> toMat3() const noexcept;
		LADYBYTE_MATH_API Matrix<T, 4> toMat4() const noexcept;
	};

	using Quat = Quaternion<float>;
	using DQuat = Quaternion<double>;

	template <Real T>
	LADYBYTE_MATH_API Quaternion<T> operator*(Quaternion<T> a, Quaternion<T> b) noexcept;

	template <Real T>
	constexpr Quaternion<T> conjugate(Quaternion<T> value) noexcept {
		return {-value.x, -value.y, -value.z, value.w};
	}

	// Requires a finite nonzero input with a representable inverse.
	template <Real T>
	LADYBYTE_MATH_API Quaternion<T> inverse(Quaternion<T> value) noexcept;
	template <Real T>
	LADYBYTE_MATH_API Quaternion<T> normalize(Quaternion<T> value) noexcept;
	template <Real T>
	LADYBYTE_MATH_API Vector<T, 3> rotate(Quaternion<T> rotation, Vector<T, 3> value) noexcept;

	// Component-wise interpolation. Use nlerp or slerp for shortest-path
	// rotation.
	template <Real T>
	constexpr Quaternion<T> lerp(Quaternion<T> a, Quaternion<T> b, T weight) noexcept {
		return {lerp(a.x, b.x, weight),
		        lerp(a.y, b.y, weight),
		        lerp(a.z, b.z, weight),
		        lerp(a.w, b.w, weight)};
	}

	template <Real T>
	LADYBYTE_MATH_API Quaternion<T> nlerp(Quaternion<T> a, Quaternion<T> b, T weight) noexcept;
	template <Real T>
	LADYBYTE_MATH_API Quaternion<T> slerp(Quaternion<T> a, Quaternion<T> b, T weight) noexcept;
	template <Real T>
	LADYBYTE_MATH_API BasicRadians<T> angularDistance(Quaternion<T> a, Quaternion<T> b) noexcept;

}  // namespace ladybyte::math
