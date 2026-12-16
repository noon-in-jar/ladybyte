#include "internal/glm_conversion.h"

#include <ladybyte/math/vector.h>

namespace ladybyte::math {

	template <Real T, std::size_t N>
	T dot(Vector<T, N> a, Vector<T, N> b) noexcept {
		return glm::dot(detail::toGlm(a), detail::toGlm(b));
	}

	template <Real T, std::size_t N>
	T lengthSquared(Vector<T, N> value) noexcept {
		return dot(value, value);
	}

	template <Real T, std::size_t N>
	T length(Vector<T, N> value) noexcept {
		if (!detail::finite(value)) {
			return glm::length(detail::toGlm(value));
		}
		const T magnitude = detail::maxMagnitude(value);
		return magnitude == T{0} ? T{0} : magnitude * glm::length(detail::toGlm(value / magnitude));
	}

	template <Real T, std::size_t N>
	T distanceSquared(Vector<T, N> a, Vector<T, N> b) noexcept {
		return lengthSquared(a - b);
	}

	template <Real T, std::size_t N>
	T distance(Vector<T, N> a, Vector<T, N> b) noexcept {
		return length(a - b);
	}

	template <Real T, std::size_t N>
	Vector<T, N>
	normalizeSafe(Vector<T, N> value, Vector<T, N> fallback, T minimumLength) noexcept {
		if (!detail::finite(value) || !isFinite(minimumLength) || minimumLength < T{0}) {
			return fallback;
		}
		const T magnitude = detail::maxMagnitude(value);
		if (magnitude == T{0}) {
			return fallback;
		}
		const auto scaled = detail::toGlm(value / magnitude);
		if (magnitude <= minimumLength / glm::length(scaled)) {
			return fallback;
		}
		return detail::fromGlm(glm::normalize(scaled));
	}

	template <Real T>
	Vector<T, 3> cross(Vector<T, 3> a, Vector<T, 3> b) noexcept {
		return detail::fromGlm(glm::cross(detail::toGlm(a), detail::toGlm(b)));
	}

	template <Real T, std::size_t N>
	Vector<T, N> project(Vector<T, N> value, Vector<T, N> onto) noexcept {
		const auto direction = normalize(onto);
		if (direction == Vector<T, N>{}) {
			return {};
		}
		return dot(value, direction) * direction;
	}

	template <Real T, std::size_t N>
	Vector<T, N> reflect(Vector<T, N> incident, Vector<T, N> normal) noexcept {
		return detail::fromGlm(glm::reflect(detail::toGlm(incident), detail::toGlm(normal)));
	}

	template <Real T, std::size_t N>
	Vector<T, N> refract(Vector<T, N> incident, Vector<T, N> normal, T eta) noexcept {
		return detail::fromGlm(glm::refract(detail::toGlm(incident), detail::toGlm(normal), eta));
	}

#define LADYBYTE_INSTANTIATE_VECTOR(T, N)                                                          \
	template T dot(Vector<T, N>, Vector<T, N>) noexcept;                                           \
	template T lengthSquared(Vector<T, N>) noexcept;                                               \
	template T length(Vector<T, N>) noexcept;                                                      \
	template T distanceSquared(Vector<T, N>, Vector<T, N>) noexcept;                               \
	template T distance(Vector<T, N>, Vector<T, N>) noexcept;                                      \
	template Vector<T, N> normalizeSafe(Vector<T, N>, Vector<T, N>, T) noexcept;                   \
	template Vector<T, N> project(Vector<T, N>, Vector<T, N>) noexcept;                            \
	template Vector<T, N> reflect(Vector<T, N>, Vector<T, N>) noexcept;                            \
	template Vector<T, N> refract(Vector<T, N>, Vector<T, N>, T) noexcept;

	LADYBYTE_INSTANTIATE_VECTOR(float, 2)
	LADYBYTE_INSTANTIATE_VECTOR(float, 3)
	LADYBYTE_INSTANTIATE_VECTOR(float, 4)
	LADYBYTE_INSTANTIATE_VECTOR(double, 2)
	LADYBYTE_INSTANTIATE_VECTOR(double, 3)
	LADYBYTE_INSTANTIATE_VECTOR(double, 4)

#undef LADYBYTE_INSTANTIATE_VECTOR

	template Vec3 cross(Vec3, Vec3) noexcept;
	template DVec3 cross(DVec3, DVec3) noexcept;

}  // namespace ladybyte::math
