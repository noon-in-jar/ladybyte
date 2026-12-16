#pragma once

#include "glm_conversion.h"

#include <ladybyte/math/matrix.h>

namespace ladybyte::math::detail {

	template <Real T, std::size_t N>
	auto toGlm(const Matrix<T, N>& value) noexcept {
		constexpr auto dimension = static_cast<glm::length_t>(N);
		glm::mat<dimension, dimension, T> result;
		for (glm::length_t i = 0; i < dimension; ++i) {
			result[i] = toGlm(value[static_cast<std::size_t>(i)]);
		}
		return result;
	}

	template <glm::length_t N, Real T, glm::qualifier Q>
	auto fromGlm(const glm::mat<N, N, T, Q>& value) noexcept {
		Matrix<T, static_cast<std::size_t>(N)> result;
		for (glm::length_t i = 0; i < N; ++i) {
			result[static_cast<std::size_t>(i)] = fromGlm(value[i]);
		}
		return result;
	}

	template <Real T, std::size_t N>
	bool finite(const Matrix<T, N>& value) noexcept {
		for (const auto& column : value.columns) {
			if (!finite(column)) {
				return false;
			}
		}
		return true;
	}

}  // namespace ladybyte::math::detail
