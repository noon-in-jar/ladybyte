#pragma once

#include <ladybyte/math/scalar.h>

#include <cmath>

namespace ladybyte::math {

	template <Real T>
	struct BasicDegrees {
		T value{};

		explicit constexpr BasicDegrees(T angle = T{0}) noexcept
		    : value(angle) {}

		constexpr bool operator==(const BasicDegrees&) const noexcept = default;
	};

	template <Real T>
	struct BasicRadians {
		T value{};

		explicit constexpr BasicRadians(T angle = T{0}) noexcept
		    : value(angle) {}

		constexpr bool operator==(const BasicRadians&) const noexcept = default;
	};

	using Degrees = BasicDegrees<float>;
	using Radians = BasicRadians<float>;
	using DDegrees = BasicDegrees<double>;
	using DRadians = BasicRadians<double>;

	template <Real T>
	constexpr BasicRadians<T> toRadians(BasicDegrees<T> angle) noexcept {
		return BasicRadians<T>{angle.value * (Pi<T> / T{180})};
	}

	template <Real T>
	constexpr BasicDegrees<T> toDegrees(BasicRadians<T> angle) noexcept {
		return BasicDegrees<T>{angle.value * (T{180} / Pi<T>)};
	}

	namespace detail {

		template <Real T>
		T wrapAngle(T value, T period) noexcept {
			const T wrapped = mod(value, period);
			return wrapped == period ? T{0} : wrapped;
		}

		template <Real T>
		T normalizeAngle(T value, T period) noexcept {
			const T half = period / T{2};
			const T wrapped = std::fmod(value, period);
			if (wrapped >= half) {
				return wrapped - period;
			}
			return wrapped < -half ? wrapped + period : wrapped;
		}

	}  // namespace detail

	template <Real T>
	BasicRadians<T> wrap(BasicRadians<T> angle) noexcept {
		return BasicRadians<T>{detail::wrapAngle(angle.value, Tau<T>)};
	}

	template <Real T>
	BasicDegrees<T> wrap(BasicDegrees<T> angle) noexcept {
		return BasicDegrees<T>{detail::wrapAngle(angle.value, T{360})};
	}

	template <Real T>
	BasicRadians<T> normalize(BasicRadians<T> angle) noexcept {
		return BasicRadians<T>{detail::normalizeAngle(angle.value, Tau<T>)};
	}

	template <Real T>
	BasicDegrees<T> normalize(BasicDegrees<T> angle) noexcept {
		return BasicDegrees<T>{detail::normalizeAngle(angle.value, T{360})};
	}

	template <Real T>
	BasicRadians<T> shortestAngularDistance(BasicRadians<T> from, BasicRadians<T> to) noexcept {
		return normalize(BasicRadians<T>{normalize(to).value - normalize(from).value});
	}

	template <Real T>
	BasicDegrees<T> shortestAngularDistance(BasicDegrees<T> from, BasicDegrees<T> to) noexcept {
		return normalize(BasicDegrees<T>{normalize(to).value - normalize(from).value});
	}

	template <Real T>
	BasicRadians<T> lerp(BasicRadians<T> from, BasicRadians<T> to, T weight) noexcept {
		return normalize(BasicRadians<T>{normalize(from).value +
		                                 weight * shortestAngularDistance(from, to).value});
	}

	template <Real T>
	BasicDegrees<T> lerp(BasicDegrees<T> from, BasicDegrees<T> to, T weight) noexcept {
		return normalize(BasicDegrees<T>{normalize(from).value +
		                                 weight * shortestAngularDistance(from, to).value});
	}

}  // namespace ladybyte::math
