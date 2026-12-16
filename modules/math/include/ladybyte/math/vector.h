#pragma once

#include <ladybyte/math/export.h>
#include <ladybyte/math/scalar.h>

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace ladybyte::math {

	template <class T>
	concept VectorComponent =
	    Real<T> || std::same_as<T, std::int32_t> || std::same_as<T, std::uint32_t>;

	template <VectorComponent T, std::size_t N>
	    requires(N >= 2 && N <= 4)
	struct Vector {
		std::array<T, N> components{};

		constexpr Vector() noexcept = default;

		explicit constexpr Vector(T value) noexcept {
			components.fill(value);
		}

		template <class... Values>
		    requires(sizeof...(Values) == N && (std::is_arithmetic_v<Values> && ...) &&
			         (Real<T> || (std::integral<Values> && ...)))
		constexpr Vector(Values... values) noexcept
		    : components{T(values)...} {}

		constexpr T& operator[](std::size_t index) noexcept {
			return components[index];
		}

		constexpr const T& operator[](std::size_t index) const noexcept {
			return components[index];
		}

		constexpr T& x() noexcept {
			return components[0];
		}

		constexpr T x() const noexcept {
			return components[0];
		}

		constexpr T& y() noexcept {
			return components[1];
		}

		constexpr T y() const noexcept {
			return components[1];
		}

		constexpr T& z() noexcept
		    requires(N >= 3)
		{
			return components[2];
		}

		constexpr T z() const noexcept
		    requires(N >= 3)
		{
			return components[2];
		}

		constexpr T& w() noexcept
		    requires(N == 4)
		{
			return components[3];
		}

		constexpr T w() const noexcept
		    requires(N == 4)
		{
			return components[3];
		}

		constexpr bool operator==(const Vector&) const noexcept = default;

		constexpr Vector& operator+=(Vector other) noexcept {
			for (std::size_t i = 0; i < N; ++i) {
				if constexpr (std::same_as<T, std::int32_t>) {
					(*this)[i] =
					    static_cast<T>(std::uint32_t((*this)[i]) + std::uint32_t(other[i]));
				} else {
					(*this)[i] += other[i];
				}
			}
			return *this;
		}

		constexpr Vector& operator-=(Vector other) noexcept {
			for (std::size_t i = 0; i < N; ++i) {
				if constexpr (std::same_as<T, std::int32_t>) {
					(*this)[i] =
					    static_cast<T>(std::uint32_t((*this)[i]) - std::uint32_t(other[i]));
				} else {
					(*this)[i] -= other[i];
				}
			}
			return *this;
		}

		constexpr Vector& operator*=(Vector other) noexcept {
			for (std::size_t i = 0; i < N; ++i) {
				if constexpr (std::same_as<T, std::int32_t>) {
					(*this)[i] =
					    static_cast<T>(std::uint32_t((*this)[i]) * std::uint32_t(other[i]));
				} else {
					(*this)[i] *= other[i];
				}
			}
			return *this;
		}

		constexpr Vector& operator/=(Vector other) noexcept {
			for (std::size_t i = 0; i < N; ++i) {
				if constexpr (std::integral<T>) {
					(*this)[i] =
					    other[i] == 0 ? T{0} : static_cast<T>(std::int64_t((*this)[i]) / other[i]);
				} else {
					(*this)[i] /= other[i];
				}
			}
			return *this;
		}

		constexpr Vector& operator*=(T scalar) noexcept {
			return *this *= Vector(scalar);
		}

		constexpr Vector& operator/=(T scalar) noexcept {
			return *this /= Vector(scalar);
		}

		friend constexpr Vector operator+(Vector a, Vector b) noexcept {
			return a += b;
		}

		friend constexpr Vector operator-(Vector a, Vector b) noexcept {
			return a -= b;
		}

		friend constexpr Vector operator*(Vector a, Vector b) noexcept {
			return a *= b;
		}

		friend constexpr Vector operator/(Vector a, Vector b) noexcept {
			return a /= b;
		}

		friend constexpr Vector operator*(Vector a, T b) noexcept {
			return a *= b;
		}

		friend constexpr Vector operator*(T a, Vector b) noexcept {
			return b *= a;
		}

		friend constexpr Vector operator/(Vector a, T b) noexcept {
			return a /= b;
		}

		constexpr Vector operator-() const noexcept
		    requires(!std::unsigned_integral<T>)
		{
			return Vector{} - *this;
		}

		static constexpr Vector zero() noexcept {
			return {};
		}

		static constexpr Vector one() noexcept {
			return Vector(T{1});
		}

		static constexpr Vector right() noexcept {
			Vector result;
			result.x() = T{1};
			return result;
		}

		static constexpr Vector up() noexcept {
			Vector result;
			result.y() = T{1};
			return result;
		}

		static constexpr Vector left() noexcept
		    requires(!std::unsigned_integral<T>)
		{
			return -right();
		}

		static constexpr Vector down() noexcept
		    requires(!std::unsigned_integral<T>)
		{
			return -up();
		}

		static constexpr Vector backward() noexcept
		    requires(N >= 3)
		{
			Vector result;
			result.z() = T{1};
			return result;
		}

		static constexpr Vector forward() noexcept
		    requires(N >= 3 && !std::unsigned_integral<T>)
		{
			return -backward();
		}
	};

	using Vec2 = Vector<float, 2>;
	using Vec3 = Vector<float, 3>;
	using Vec4 = Vector<float, 4>;
	using DVec2 = Vector<double, 2>;
	using DVec3 = Vector<double, 3>;
	using DVec4 = Vector<double, 4>;
	using IVec2 = Vector<std::int32_t, 2>;
	using IVec3 = Vector<std::int32_t, 3>;
	using IVec4 = Vector<std::int32_t, 4>;
	using UVec2 = Vector<std::uint32_t, 2>;
	using UVec3 = Vector<std::uint32_t, 3>;
	using UVec4 = Vector<std::uint32_t, 4>;

	template <VectorComponent T, std::size_t N>
	constexpr Vector<T, N> min(Vector<T, N> a, Vector<T, N> b) noexcept {
		for (std::size_t i = 0; i < N; ++i) {
			a[i] = min(a[i], b[i]);
		}
		return a;
	}

	template <VectorComponent T, std::size_t N>
	constexpr Vector<T, N> max(Vector<T, N> a, Vector<T, N> b) noexcept {
		for (std::size_t i = 0; i < N; ++i) {
			a[i] = max(a[i], b[i]);
		}
		return a;
	}

	template <Real T, std::size_t N>
	bool
	approximatelyEqual(Vector<T, N> a, Vector<T, N> b, T tolerance = T{8} * Epsilon<T>) noexcept {
		for (std::size_t i = 0; i < N; ++i) {
			if (!approximatelyEqual(a[i], b[i], tolerance)) {
				return false;
			}
		}
		return true;
	}

	template <Real T, std::size_t N>
	constexpr Vector<T, N> lerp(Vector<T, N> a, Vector<T, N> b, T weight) noexcept {
		for (std::size_t i = 0; i < N; ++i) {
			a[i] = lerp(a[i], b[i], weight);
		}
		return a;
	}

	template <Real T, std::size_t N>
	LADYBYTE_MATH_API T dot(Vector<T, N> a, Vector<T, N> b) noexcept;
	template <Real T, std::size_t N>
	LADYBYTE_MATH_API T lengthSquared(Vector<T, N> value) noexcept;
	template <Real T, std::size_t N>
	LADYBYTE_MATH_API T length(Vector<T, N> value) noexcept;
	template <Real T, std::size_t N>
	LADYBYTE_MATH_API T distanceSquared(Vector<T, N> a, Vector<T, N> b) noexcept;
	template <Real T, std::size_t N>
	LADYBYTE_MATH_API T distance(Vector<T, N> a, Vector<T, N> b) noexcept;
	template <Real T, std::size_t N>
	LADYBYTE_MATH_API Vector<T, N>
	normalizeSafe(Vector<T, N> value, Vector<T, N> fallback = {}, T minimumLength = T{0}) noexcept;

	template <Real T, std::size_t N>
	Vector<T, N> normalize(Vector<T, N> value) noexcept {
		return normalizeSafe(value);
	}

	template <Real T>
	constexpr T cross(Vector<T, 2> a, Vector<T, 2> b) noexcept {
		return a.x() * b.y() - a.y() * b.x();
	}

	template <Real T>
	LADYBYTE_MATH_API Vector<T, 3> cross(Vector<T, 3> a, Vector<T, 3> b) noexcept;
	template <Real T, std::size_t N>
	LADYBYTE_MATH_API Vector<T, N> project(Vector<T, N> value, Vector<T, N> onto) noexcept;

	template <Real T, std::size_t N>
	Vector<T, N> reject(Vector<T, N> value, Vector<T, N> onto) noexcept {
		return value - project(value, onto);
	}

	// Reflection and refraction take unit normals. Refraction also takes a unit
	// incident direction.
	template <Real T, std::size_t N>
	LADYBYTE_MATH_API Vector<T, N> reflect(Vector<T, N> incident, Vector<T, N> normal) noexcept;
	template <Real T, std::size_t N>
	LADYBYTE_MATH_API Vector<T, N>
	refract(Vector<T, N> incident, Vector<T, N> normal, T eta) noexcept;

}  // namespace ladybyte::math
