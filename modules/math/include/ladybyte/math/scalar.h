#pragma once

#include <cmath>
#include <concepts>
#include <limits>
#include <numbers>
#include <type_traits>

namespace ladybyte::math {

	template <class T>
	concept Real = std::same_as<T, float> || std::same_as<T, double>;

	template <Real T = float>
	inline constexpr T Pi = std::numbers::pi_v<T>;
	template <Real T = float>
	inline constexpr T Tau = T{2} * Pi<T>;
	template <Real T = float>
	inline constexpr T HalfPi = Pi<T> / T{2};
	template <Real T = float>
	inline constexpr T E = std::numbers::e_v<T>;
	template <Real T = float>
	inline constexpr T Epsilon = std::numeric_limits<T>::epsilon();
	template <Real T = float>
	inline constexpr T Infinity = std::numeric_limits<T>::infinity();

	template <std::signed_integral T>
	constexpr auto abs(T value) noexcept {
		using U = std::make_unsigned_t<T>;
		return value < 0 ? static_cast<U>(U{0} - static_cast<U>(value)) : static_cast<U>(value);
	}

	template <std::unsigned_integral T>
	constexpr T abs(T value) noexcept {
		return value;
	}

	template <Real T>
	constexpr T abs(T value) noexcept {
		if (value == T{0}) {
			return T{0};
		}
		return value < T{0} ? -value : value;
	}

	template <class T>
	    requires std::is_arithmetic_v<T>
	constexpr T min(T a, T b) noexcept {
		return b < a ? b : a;
	}

	template <class T>
	    requires std::is_arithmetic_v<T>
	constexpr T max(T a, T b) noexcept {
		return a < b ? b : a;
	}

	// Requires lower <= upper. A NaN value propagates.
	template <class T>
	    requires std::is_arithmetic_v<T>
	constexpr T clamp(T value, T lower, T upper) noexcept {
		return min(max(value, lower), upper);
	}

	template <Real T>
	constexpr T saturate(T value) noexcept {
		return clamp(value, T{0}, T{1});
	}

	template <class T>
	    requires std::is_arithmetic_v<T>
	constexpr int sign(T value) noexcept {
		return (T{0} < value) - (value < T{0});
	}

	template <Real T>
	T floor(T value) noexcept {
		return std::floor(value);
	}

	template <Real T>
	T ceil(T value) noexcept {
		return std::ceil(value);
	}

	template <Real T>
	T round(T value) noexcept {
		return std::round(value);
	}

	template <Real T>
	T trunc(T value) noexcept {
		return std::trunc(value);
	}

	template <Real T>
	T fract(T value) noexcept {
		return value - floor(value);
	}

	// Floor-based remainder, with the sign of the divisor. Zero divisor yields
	// NaN.
	template <Real T>
	T mod(T value, T divisor) noexcept {
		if (!std::isfinite(value) || !std::isfinite(divisor) || divisor == T{0}) {
			return std::numeric_limits<T>::quiet_NaN();
		}

		const T remainder = std::fmod(value, divisor);
		if (remainder == T{0}) {
			return std::copysign(T{0}, divisor);
		}
		return std::signbit(remainder) == std::signbit(divisor) ? remainder : remainder + divisor;
	}

	template <Real T>
	T sqrt(T value) noexcept {
		return std::sqrt(value);
	}

	template <Real T>
	T inverseSqrt(T value) noexcept {
		return T{1} / sqrt(value);
	}

	template <Real T>
	T pow(T base, T exponent) noexcept {
		return std::pow(base, exponent);
	}

	template <Real T>
	T exp(T value) noexcept {
		return std::exp(value);
	}

	template <Real T>
	T log(T value) noexcept {
		return std::log(value);
	}

	template <Real T>
	T log2(T value) noexcept {
		return std::log2(value);
	}

	template <Real T>
	T sin(T radians) noexcept {
		return std::sin(radians);
	}

	template <Real T>
	T cos(T radians) noexcept {
		return std::cos(radians);
	}

	template <Real T>
	T tan(T radians) noexcept {
		return std::tan(radians);
	}

	template <Real T>
	T asin(T value) noexcept {
		return std::asin(value);
	}

	template <Real T>
	T acos(T value) noexcept {
		return std::acos(value);
	}

	template <Real T>
	T atan(T value) noexcept {
		return std::atan(value);
	}

	template <Real T>
	T atan2(T y, T x) noexcept {
		return std::atan2(y, x);
	}

	template <Real T>
	constexpr T lerp(T a, T b, T weight) noexcept {
		return std::lerp(a, b, weight);
	}

	template <Real T>
	constexpr T inverseLerp(T a, T b, T value) noexcept {
		return a == b ? std::numeric_limits<T>::quiet_NaN() : (value - a) / (b - a);
	}

	template <Real T>
	constexpr T remap(T fromA, T fromB, T toA, T toB, T value) noexcept {
		const T weight = inverseLerp(fromA, fromB, value);
		return weight != weight ? weight : lerp(toA, toB, weight);
	}

	template <Real T>
	constexpr T smoothstep(T a, T b, T value) noexcept {
		const T t = saturate(inverseLerp(a, b, value));
		return t * t * (T{3} - T{2} * t);
	}

	template <Real T>
	bool isFinite(T value) noexcept {
		return std::isfinite(value);
	}

	template <Real T>
	bool isNaN(T value) noexcept {
		return std::isnan(value);
	}

	template <Real T>
	bool isInfinity(T value) noexcept {
		return std::isinf(value);
	}

	template <Real T>
	bool approximatelyEqual(T a, T b, T tolerance = T{8} * Epsilon<T>) noexcept {
		if (!isFinite(tolerance) || tolerance < T{0} || isNaN(a) || isNaN(b)) {
			return false;
		}
		if (a == b) {
			return true;
		}
		if (!isFinite(a) || !isFinite(b)) {
			return false;
		}
		const T scale = max(T{1}, max(abs(a), abs(b)));
		return abs(a / scale - b / scale) <= tolerance;
	}

}  // namespace ladybyte::math
