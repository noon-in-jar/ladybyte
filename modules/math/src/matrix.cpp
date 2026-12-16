#include "internal/glm_matrix.h"

#include <ladybyte/math/matrix.h>

#include <limits>

#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>

namespace ladybyte::math {

	template <Real T, std::size_t N>
	Matrix<T, N> operator*(const Matrix<T, N>& a, const Matrix<T, N>& b) noexcept {
		return detail::fromGlm(detail::toGlm(a) * detail::toGlm(b));
	}

	template <Real T, std::size_t N>
	Vector<T, N> operator*(const Matrix<T, N>& matrix, Vector<T, N> value) noexcept {
		return detail::fromGlm(detail::toGlm(matrix) * detail::toGlm(value));
	}

	template <Real T, std::size_t N>
	Matrix<T, N> transpose(const Matrix<T, N>& matrix) noexcept {
		return detail::fromGlm(glm::transpose(detail::toGlm(matrix)));
	}

	template <Real T, std::size_t N>
	T determinant(const Matrix<T, N>& matrix) noexcept {
		return glm::determinant(detail::toGlm(matrix));
	}

	template <Real T, std::size_t N>
	Matrix<T, N> inverse(const Matrix<T, N>& matrix) noexcept {
		return detail::fromGlm(glm::inverse(detail::toGlm(matrix)));
	}

	namespace {

		template <std::size_t N>
		std::optional<Matrix<double, N>> inverseScaled(Matrix<double, N> matrix,
		                                               double tolerance) noexcept {
			std::array<double, N> magnitudes{};
			for (std::size_t column = 0; column < N; ++column) {
				const double magnitude = detail::maxMagnitude(matrix[column]);
				if (magnitude == 0.0) {
					return std::nullopt;
				}
				magnitudes[column] = magnitude;
				matrix[column] /= magnitude;
			}

			const auto scaled = detail::toGlm(matrix);
			if (abs(glm::determinant(scaled)) <= tolerance) {
				return std::nullopt;
			}

			auto inverted = detail::fromGlm(glm::inverse(scaled));
			for (std::size_t column = 0; column < N; ++column) {
				for (std::size_t row = 0; row < N; ++row) {
					inverted(row, column) /= magnitudes[row];
				}
			}
			return inverted;
		}

		template <std::size_t N>
		bool isAffine(const Matrix<double, N>& matrix) noexcept {
			for (std::size_t column = 0; column < N - 1; ++column) {
				if (matrix(N - 1, column) != 0.0) {
					return false;
				}
			}
			return matrix(N - 1, N - 1) == 1.0;
		}

		template <std::size_t N>
		std::optional<Matrix<double, N>> inverseAffine(const Matrix<double, N>& matrix,
		                                               double tolerance) noexcept {
			Matrix<double, N - 1> linear;
			Vector<double, N - 1> translation;
			for (std::size_t row = 0; row < N - 1; ++row) {
				for (std::size_t column = 0; column < N - 1; ++column) {
					linear(row, column) = matrix(row, column);
				}
				translation[row] = matrix(row, N - 1);
			}
			const auto inverted = inverseScaled(linear, tolerance);
			if (!inverted) {
				return std::nullopt;
			}
			const auto offset = *inverted * -translation;

			Matrix<double, N> result;
			for (std::size_t row = 0; row < N - 1; ++row) {
				for (std::size_t column = 0; column < N - 1; ++column) {
					result(row, column) = (*inverted)(row, column);
				}
				result(row, N - 1) = offset[row];
			}
			return result;
		}

	}  // namespace

	template <Real T, std::size_t N>
	std::optional<Matrix<T, N>> tryInverse(const Matrix<T, N>& matrix, T tolerance) noexcept {
		if (!detail::finite(matrix) || !isFinite(tolerance) || tolerance < T{0}) {
			return std::nullopt;
		}

		Matrix<double, N> wide;
		for (std::size_t column = 0; column < N; ++column) {
			for (std::size_t row = 0; row < N; ++row) {
				wide(row, column) = matrix(row, column);
			}
		}

		std::optional<Matrix<double, N>> inverted;
		if constexpr (N >= 3) {
			if (isAffine(wide)) {
				inverted = inverseAffine(wide, tolerance);
			} else {
				inverted = inverseScaled(wide, tolerance);
			}
		} else {
			inverted = inverseScaled(wide, tolerance);
		}
		if (!inverted) {
			return std::nullopt;
		}

		Matrix<T, N> result;
		for (std::size_t column = 0; column < N; ++column) {
			for (std::size_t row = 0; row < N; ++row) {
				const double value = (*inverted)(row, column);
				if (!isFinite(value) || abs(value) > std::numeric_limits<T>::max()) {
					return std::nullopt;
				}
				result(row, column) = static_cast<T>(value);
			}
		}
		return result;
	}

	template <Real T>
	Matrix<T, 3> rotationMatrix(BasicRadians<T> angle) noexcept {
		const auto rotated =
		    glm::rotate(glm::mat<4, 4, T>{T{1}}, angle.value, glm::vec<3, T>{0, 0, 1});
		return detail::fromGlm(glm::mat<3, 3, T>{rotated});
	}

	template <Real T>
	Matrix<T, 4> rotationMatrix(Vector<T, 3> axis, BasicRadians<T> angle) noexcept {
		const auto unit = normalize(axis);
		if (unit == Vector<T, 3>{}) {
			return {};
		}
		return detail::fromGlm(
		    glm::rotate(glm::mat<4, 4, T>{T{1}}, angle.value, detail::toGlm(unit)));
	}

	template <Real T>
	std::optional<Matrix<T, 4>>
	orthographicRH_ZO(T left, T right, T bottom, T top, T nearDistance, T farDistance) noexcept {
		if (!isFinite(left) || !isFinite(right) || !isFinite(bottom) || !isFinite(top) ||
		    !isFinite(nearDistance) || !isFinite(farDistance) || left == right || bottom == top ||
		    nearDistance < T{0} || farDistance <= nearDistance) {
			return std::nullopt;
		}
		const auto result =
		    detail::fromGlm(glm::orthoRH_ZO(left, right, bottom, top, nearDistance, farDistance));
		if (!detail::finite(result) || result(0, 0) == T{0} || result(1, 1) == T{0} ||
		    result(2, 2) == T{0}) {
			return std::nullopt;
		}
		return result;
	}

	template <Real T>
	std::optional<Matrix<T, 4>> perspectiveRH_ZO(BasicRadians<T> verticalFov,
	                                             T aspect,
	                                             T nearDistance,
	                                             T farDistance) noexcept {
		if (!(verticalFov.value > T{0} && verticalFov.value < Pi<T>) || !isFinite(aspect) ||
		    aspect <= T{0} || !isFinite(nearDistance) || nearDistance <= T{0} ||
		    !isFinite(farDistance) || farDistance <= nearDistance) {
			return std::nullopt;
		}
		// GLM 1.0.3 asserts when aspect equals machine epsilon. Build at unit
		// aspect and apply the horizontal scale separately.
		auto result = detail::fromGlm(
		    glm::perspectiveRH_ZO(verticalFov.value, T{1}, nearDistance, farDistance));
		result(0, 0) /= aspect;
		if (!detail::finite(result) || result(0, 0) == T{0} || result(1, 1) == T{0} ||
		    result(2, 3) == T{0}) {
			return std::nullopt;
		}
		return result;
	}

	template <Real T>
	std::optional<Matrix<T, 4>>
	lookAtRH(Vector<T, 3> eye, Vector<T, 3> target, Vector<T, 3> up) noexcept {
		const auto forward = normalize(target - eye);
		const auto side = normalizeSafe(cross(forward, normalize(up)), {}, T{8} * Epsilon<T>);
		if (side == Vector<T, 3>{}) {
			return std::nullopt;
		}
		const auto correctedUp = cross(side, forward);
		const auto orientation =
		    glm::lookAtRH(glm::vec<3, T>{T{0}}, detail::toGlm(forward), detail::toGlm(correctedUp));
		const auto result = detail::fromGlm(glm::translate(orientation, detail::toGlm(-eye)));
		if (!detail::finite(result)) {
			return std::nullopt;
		}
		return result;
	}

#define LADYBYTE_INSTANTIATE_MATRIX(T, N)                                                          \
	template Matrix<T, N> operator*(const Matrix<T, N>&, const Matrix<T, N>&) noexcept;            \
	template Vector<T, N> operator*(const Matrix<T, N>&, Vector<T, N>) noexcept;                   \
	template Matrix<T, N> transpose(const Matrix<T, N>&) noexcept;                                 \
	template T determinant(const Matrix<T, N>&) noexcept;                                          \
	template Matrix<T, N> inverse(const Matrix<T, N>&) noexcept;                                   \
	template std::optional<Matrix<T, N>> tryInverse(const Matrix<T, N>&, T) noexcept;

#define LADYBYTE_INSTANTIATE_CAMERA(T)                                                             \
	template Matrix<T, 3> rotationMatrix(BasicRadians<T>) noexcept;                                \
	template Matrix<T, 4> rotationMatrix(Vector<T, 3>, BasicRadians<T>) noexcept;                  \
	template std::optional<Matrix<T, 4>> orthographicRH_ZO(T, T, T, T, T, T) noexcept;             \
	template std::optional<Matrix<T, 4>> perspectiveRH_ZO(BasicRadians<T>, T, T, T) noexcept;      \
	template std::optional<Matrix<T, 4>> lookAtRH(                                                 \
	    Vector<T, 3>, Vector<T, 3>, Vector<T, 3>) noexcept;

	LADYBYTE_INSTANTIATE_MATRIX(float, 2)
	LADYBYTE_INSTANTIATE_MATRIX(float, 3)
	LADYBYTE_INSTANTIATE_MATRIX(float, 4)
	LADYBYTE_INSTANTIATE_MATRIX(double, 2)
	LADYBYTE_INSTANTIATE_MATRIX(double, 3)
	LADYBYTE_INSTANTIATE_MATRIX(double, 4)
	LADYBYTE_INSTANTIATE_CAMERA(float)
	LADYBYTE_INSTANTIATE_CAMERA(double)

#undef LADYBYTE_INSTANTIATE_MATRIX
#undef LADYBYTE_INSTANTIATE_CAMERA

}  // namespace ladybyte::math
