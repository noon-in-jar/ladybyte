#pragma once

#include <ladybyte/math/vector.h>

#include <cstddef>
#include <numeric>
#include <optional>
#include <type_traits>

namespace ladybyte::math {

	// Closed bounds. Reversed or nonfinite endpoints describe an invalid box.
	template <VectorComponent T, std::size_t N>
	    requires(N == 2 || N == 3)
	struct Box {
		Vector<T, N> minimum{};
		Vector<T, N> maximum{};

		constexpr bool operator==(const Box&) const noexcept = default;

		constexpr bool isValid() const noexcept {
			for (std::size_t i = 0; i < N; ++i) {
				if constexpr (Real<T>) {
					if (!isFinite(minimum[i]) || !isFinite(maximum[i])) {
						return false;
					}
				}
				if (minimum[i] > maximum[i]) {
					return false;
				}
			}
			return true;
		}

		// Integral boxes use double to retain fractional centers and full
		// extents.
		using Measure = std::conditional_t<Real<T>, T, double>;

		constexpr Vector<Measure, N> center() const noexcept {
			Vector<Measure, N> result;
			for (std::size_t i = 0; i < N; ++i) {
				result[i] = std::midpoint(Measure(minimum[i]), Measure(maximum[i]));
			}
			return result;
		}

		constexpr Vector<Measure, N> size() const noexcept {
			Vector<Measure, N> result;
			for (std::size_t i = 0; i < N; ++i) {
				result[i] = Measure(maximum[i]) - Measure(minimum[i]);
			}
			return result;
		}

		constexpr bool contains(Vector<T, N> point) const noexcept {
			if (!isValid()) {
				return false;
			}
			for (std::size_t i = 0; i < N; ++i) {
				if (!(point[i] >= minimum[i] && point[i] <= maximum[i])) {
					return false;
				}
			}
			return true;
		}

		constexpr Vector<T, N> closestPoint(Vector<T, N> point) const noexcept {
			if (isValid()) {
				for (std::size_t i = 0; i < N; ++i) {
					point[i] = clamp(point[i], minimum[i], maximum[i]);
				}
			}
			return point;
		}

		double distance(Vector<T, N> point) const noexcept {
			if (!isValid()) {
				return Infinity<double>;
			}
			const auto closest = closestPoint(point);
			Vector<double, N> delta;
			for (std::size_t i = 0; i < N; ++i) {
				delta[i] = double(point[i]) - double(closest[i]);
			}
			return length(delta);
		}

		constexpr Box bounds() const noexcept {
			return *this;
		}
	};

	using Rect = Box<float, 2>;
	using RectI = Box<std::int32_t, 2>;
	using AABB2 = Box<float, 2>;
	using AABB3 = Box<float, 3>;

	template <VectorComponent T, std::size_t N>
	constexpr std::optional<Box<T, N>> intersection(const Box<T, N>& a,
	                                                const Box<T, N>& b) noexcept {
		if (!a.isValid() || !b.isValid()) {
			return std::nullopt;
		}
		const Box<T, N> overlap{max(a.minimum, b.minimum), min(a.maximum, b.maximum)};
		if (!overlap.isValid()) {
			return std::nullopt;
		}
		return overlap;
	}

	template <VectorComponent T, std::size_t N>
	constexpr bool overlaps(const Box<T, N>& a, const Box<T, N>& b) noexcept {
		return intersection(a, b).has_value();
	}

	// A ray is origin + t * direction, t >= 0. Direction need not have unit
	// length.
	template <std::size_t N>
	    requires(N == 2 || N == 3)
	struct Ray {
		Vector<float, N> origin{};
		Vector<float, N> direction = Vector<float, N>::right();

		constexpr Vector<float, N> pointAt(float parameter) const noexcept {
			return origin + direction * parameter;
		}

		LADYBYTE_MATH_API double closestParameter(Vector<float, N> point) const noexcept;
		LADYBYTE_MATH_API Vector<float, N> closestPoint(Vector<float, N> point) const noexcept;
		LADYBYTE_MATH_API double distance(Vector<float, N> point) const noexcept;
	};

	using Ray2 = Ray<2>;
	using Ray3 = Ray<3>;

	struct RayInterval {
		double enter{};
		double exit{};
	};

	template <std::size_t N>
	LADYBYTE_MATH_API std::optional<RayInterval> intersect(const Ray<N>& ray,
	                                                       const Box<float, N>& box) noexcept;

	template <std::size_t N>
	    requires(N == 2 || N == 3)
	struct Ball {
		Vector<float, N> center{};
		float radius{};

		LADYBYTE_MATH_API bool isValid() const noexcept;
		LADYBYTE_MATH_API bool contains(Vector<float, N> point) const noexcept;
		LADYBYTE_MATH_API Vector<float, N> closestPoint(Vector<float, N> point) const noexcept;
		LADYBYTE_MATH_API double distance(Vector<float, N> point) const noexcept;
		LADYBYTE_MATH_API Box<float, N> bounds() const noexcept;

		constexpr Vector<float, N> size() const noexcept {
			return Vector<float, N>(2.0F * radius);
		}
	};

	using Circle = Ball<2>;
	using Sphere = Ball<3>;

	template <std::size_t N>
	LADYBYTE_MATH_API bool overlaps(const Ball<N>& a, const Ball<N>& b) noexcept;

	template <std::size_t N>
	LADYBYTE_MATH_API bool overlaps(const Ball<N>& ball, const Box<float, N>& box) noexcept;

	template <std::size_t N>
	LADYBYTE_MATH_API std::optional<RayInterval> intersect(const Ray<N>& ray,
	                                                       const Ball<N>& ball) noexcept;

	// Unit normal and plane equation dot(normal, point) + offset = 0.
	// The default plane is the XZ plane with normal +Y.
	class Plane {
	public:
		static LADYBYTE_MATH_API std::optional<Plane> fromPointNormal(Vec3 point,
		                                                              Vec3 normal) noexcept;
		static LADYBYTE_MATH_API std::optional<Plane> fromPoints(Vec3 a, Vec3 b, Vec3 c) noexcept;

		constexpr Vec3 normal() const noexcept {
			return normal_;
		}

		constexpr double offset() const noexcept {
			return offset_;
		}

		LADYBYTE_MATH_API double signedDistance(Vec3 point) const noexcept;
		LADYBYTE_MATH_API double distance(Vec3 point) const noexcept;
		LADYBYTE_MATH_API bool contains(Vec3 point, double tolerance = 0.0) const noexcept;
		LADYBYTE_MATH_API Vec3 closestPoint(Vec3 point) const noexcept;

	private:
		Vec3 normal_ = Vec3::up();
		double offset_{};
	};

	LADYBYTE_MATH_API std::optional<double> intersect(const Ray3& ray, const Plane& plane) noexcept;
	LADYBYTE_MATH_API bool overlaps(const Sphere& sphere, const Plane& plane) noexcept;

}  // namespace ladybyte::math
