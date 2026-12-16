#pragma once

#include <ladybyte/math/vector.h>

#include <glm/glm.hpp>

namespace ladybyte::math::detail {

	static_assert(GLM_VERSION_MAJOR == 1 && GLM_VERSION_MINOR == 0 && GLM_VERSION_PATCH == 3,
	              "Ladybyte Math requires GLM 1.0.3");

	template <Real T, std::size_t N>
	auto toGlm(Vector<T, N> value) noexcept {
		glm::vec<static_cast<glm::length_t>(N), T> result;
		for (glm::length_t i = 0; i < static_cast<glm::length_t>(N); ++i) {
			result[i] = value[static_cast<std::size_t>(i)];
		}
		return result;
	}

	template <glm::length_t N, Real T, glm::qualifier Q>
	auto fromGlm(const glm::vec<N, T, Q>& value) noexcept {
		Vector<T, static_cast<std::size_t>(N)> result;
		for (glm::length_t i = 0; i < N; ++i) {
			result[static_cast<std::size_t>(i)] = value[i];
		}
		return result;
	}

	template <Real T, std::size_t N>
	bool finite(Vector<T, N> value) noexcept {
		for (const T component : value.components) {
			if (!isFinite(component)) {
				return false;
			}
		}
		return true;
	}

	template <Real T, std::size_t N>
	T maxMagnitude(Vector<T, N> value) noexcept {
		T largest{};
		for (const T component : value.components) {
			largest = max(largest, abs(component));
		}
		return largest;
	}

}  // namespace ladybyte::math::detail
