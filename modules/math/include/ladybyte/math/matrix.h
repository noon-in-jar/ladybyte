#pragma once

#include <ladybyte/math/angle.h>
#include <ladybyte/math/vector.h>

#include <array>
#include <cstddef>
#include <optional>

namespace ladybyte::math {

	// Column-major storage. Use matrix[column][row] or matrix(row, column).
	// Matrices act on column vectors; in A * B, B acts first.
	template <Real T, std::size_t N>
	    requires(N >= 2 && N <= 4)
	struct Matrix {
		std::array<Vector<T, N>, N> columns{};

		constexpr Matrix() noexcept
		    : Matrix(T{1}) {}

		explicit constexpr Matrix(T diagonal) noexcept {
			for (std::size_t i = 0; i < N; ++i) {
				columns[i][i] = diagonal;
			}
		}

		explicit constexpr Matrix(std::array<Vector<T, N>, N> values) noexcept
		    : columns(values) {}

		constexpr Vector<T, N>& operator[](std::size_t column) noexcept {
			return columns[column];
		}

		constexpr const Vector<T, N>& operator[](std::size_t column) const noexcept {
			return columns[column];
		}

		constexpr T& operator()(std::size_t row, std::size_t column) noexcept {
			return columns[column][row];
		}

		constexpr const T& operator()(std::size_t row, std::size_t column) const noexcept {
			return columns[column][row];
		}

		constexpr bool operator==(const Matrix&) const noexcept = default;

		static constexpr Matrix identity() noexcept {
			return {};
		}

		static constexpr Matrix zero() noexcept {
			return Matrix(T{0});
		}
	};

	using Mat2 = Matrix<float, 2>;
	using Mat3 = Matrix<float, 3>;
	using Mat4 = Matrix<float, 4>;
	using DMat2 = Matrix<double, 2>;
	using DMat3 = Matrix<double, 3>;
	using DMat4 = Matrix<double, 4>;

	template <Real T, std::size_t N>
	LADYBYTE_MATH_API Matrix<T, N> operator*(const Matrix<T, N>& a, const Matrix<T, N>& b) noexcept;
	template <Real T, std::size_t N>
	LADYBYTE_MATH_API Vector<T, N> operator*(const Matrix<T, N>& matrix,
	                                         Vector<T, N> value) noexcept;

	template <Real T, std::size_t N>
	bool approximatelyEqual(const Matrix<T, N>& a,
	                        const Matrix<T, N>& b,
	                        T tolerance = T{8} * Epsilon<T>) noexcept {
		for (std::size_t i = 0; i < N; ++i) {
			if (!approximatelyEqual(a[i], b[i], tolerance)) {
				return false;
			}
		}
		return true;
	}

	template <Real T, std::size_t N>
	LADYBYTE_MATH_API Matrix<T, N> transpose(const Matrix<T, N>& matrix) noexcept;
	template <Real T, std::size_t N>
	LADYBYTE_MATH_API T determinant(const Matrix<T, N>& matrix) noexcept;
	// Requires a finite, invertible matrix with a representable result.
	template <Real T, std::size_t N>
	LADYBYTE_MATH_API Matrix<T, N> inverse(const Matrix<T, N>& matrix) noexcept;
	// Tolerance applies to the absolute determinant after scaling each column
	// by its largest magnitude. For affine Mat3/Mat4 it applies to the linear
	// block.
	template <Real T, std::size_t N>
	LADYBYTE_MATH_API std::optional<Matrix<T, N>>
	tryInverse(const Matrix<T, N>& matrix, T tolerance = T{8} * Epsilon<T>) noexcept;

	template <Real T, std::size_t N>
	    requires(N == 2 || N == 3)
	constexpr Matrix<T, N + 1> translationMatrix(Vector<T, N> translation) noexcept {
		Matrix<T, N + 1> result;
		for (std::size_t i = 0; i < N; ++i) {
			result(i, N) = translation[i];
		}
		return result;
	}

	template <Real T, std::size_t N>
	    requires(N == 2 || N == 3)
	constexpr Matrix<T, N + 1> scalingMatrix(Vector<T, N> factors) noexcept {
		Matrix<T, N + 1> result;
		for (std::size_t i = 0; i < N; ++i) {
			result(i, i) = factors[i];
		}
		return result;
	}

	template <Real T>
	LADYBYTE_MATH_API Matrix<T, 3> rotationMatrix(BasicRadians<T> angle) noexcept;
	// A zero or nonfinite axis yields identity.
	template <Real T>
	LADYBYTE_MATH_API Matrix<T, 4> rotationMatrix(Vector<T, 3> axis,
	                                              BasicRadians<T> angle) noexcept;

	template <Real T>
	LADYBYTE_MATH_API std::optional<Matrix<T, 4>>
	orthographicRH_ZO(T left, T right, T bottom, T top, T nearDistance, T farDistance) noexcept;
	template <Real T>
	LADYBYTE_MATH_API std::optional<Matrix<T, 4>>
	perspectiveRH_ZO(BasicRadians<T> verticalFov, T aspect, T nearDistance, T farDistance) noexcept;
	template <Real T>
	LADYBYTE_MATH_API std::optional<Matrix<T, 4>>
	lookAtRH(Vector<T, 3> eye, Vector<T, 3> target, Vector<T, 3> up) noexcept;

	// Use affine matrices. For projective matrices use projectPoint and check
	// its result.
	template <Real T, std::size_t N>
	    requires(N == 2 || N == 3)
	Vector<T, N> transformPoint(const Matrix<T, N + 1>& matrix, Vector<T, N> point) noexcept {
		Vector<T, N + 1> homogeneous;
		for (std::size_t i = 0; i < N; ++i) {
			homogeneous[i] = point[i];
		}
		homogeneous[N] = T{1};
		const auto transformed = matrix * homogeneous;
		for (std::size_t i = 0; i < N; ++i) {
			point[i] = transformed[i];
		}
		return point;
	}

	template <Real T, std::size_t N>
	    requires(N == 2 || N == 3)
	Vector<T, N> transformDirection(const Matrix<T, N + 1>& matrix,
	                                Vector<T, N> direction) noexcept {
		Vector<T, N + 1> homogeneous;
		for (std::size_t i = 0; i < N; ++i) {
			homogeneous[i] = direction[i];
		}
		const auto transformed = matrix * homogeneous;
		for (std::size_t i = 0; i < N; ++i) {
			direction[i] = transformed[i];
		}
		return direction;
	}

	template <Real T, std::size_t N>
	    requires(N == 2 || N == 3)
	std::optional<Vector<T, N>> projectPoint(const Matrix<T, N + 1>& matrix,
	                                         Vector<T, N> point) noexcept {
		Vector<T, N + 1> homogeneous;
		for (std::size_t i = 0; i < N; ++i) {
			homogeneous[i] = point[i];
		}
		homogeneous[N] = T{1};
		const auto transformed = matrix * homogeneous;
		if (!isFinite(transformed[N]) || transformed[N] == T{0}) {
			return std::nullopt;
		}
		for (std::size_t i = 0; i < N; ++i) {
			point[i] = transformed[i] / transformed[N];
			if (!isFinite(point[i])) {
				return std::nullopt;
			}
		}
		return point;
	}

}  // namespace ladybyte::math
