#include "internal/glm_conversion.h"

#include <ladybyte/math/geometry.h>

namespace ladybyte::math {

	namespace {

		template <std::size_t N>
		Vector<double, N> widen(Vector<float, N> value) noexcept {
			Vector<double, N> result;
			for (std::size_t i = 0; i < N; ++i) {
				result[i] = value[i];
			}
			return result;
		}

		template <std::size_t N>
		Vector<float, N> narrow(Vector<double, N> value) noexcept {
			Vector<float, N> result;
			constexpr double limit = std::numeric_limits<float>::max();
			for (std::size_t i = 0; i < N; ++i) {
				if (value[i] > limit) {
					result[i] = Infinity<>;
				} else if (value[i] < -limit) {
					result[i] = -Infinity<>;
				} else {
					result[i] = static_cast<float>(value[i]);
				}
			}
			return result;
		}

		template <std::size_t N>
		bool finite(const Ray<N>& ray) noexcept {
			return detail::finite(ray.origin) && detail::finite(ray.direction);
		}

	}  // namespace

	template <std::size_t N>
	    requires(N == 2 || N == 3)
	double Ray<N>::closestParameter(Vector<float, N> point) const noexcept {
		const auto heading = widen(direction);
		const double squaredLength = lengthSquared(heading);
		if (squaredLength == 0.0) {
			return 0.0;
		}
		return max(dot(widen(point) - widen(origin), heading) / squaredLength, 0.0);
	}

	template <std::size_t N>
	    requires(N == 2 || N == 3)
	Vector<float, N> Ray<N>::closestPoint(Vector<float, N> point) const noexcept {
		return narrow(widen(origin) + widen(direction) * closestParameter(point));
	}

	template <std::size_t N>
	    requires(N == 2 || N == 3)
	double Ray<N>::distance(Vector<float, N> point) const noexcept {
		return length((widen(point) - widen(origin)) - widen(direction) * closestParameter(point));
	}

	template <std::size_t N>
	std::optional<RayInterval> intersect(const Ray<N>& ray, const Box<float, N>& box) noexcept {
		if (!finite(ray) || !box.isValid()) {
			return std::nullopt;
		}
		if (ray.direction == Vector<float, N>{}) {
			return box.contains(ray.origin) ? std::optional{RayInterval{}} : std::nullopt;
		}

		RayInterval interval{0.0, Infinity<double>};
		for (std::size_t axis = 0; axis < N; ++axis) {
			const double origin = ray.origin[axis];
			const double direction = ray.direction[axis];
			if (direction == 0.0) {
				if (origin < box.minimum[axis] || origin > box.maximum[axis]) {
					return std::nullopt;
				}
				continue;
			}
			const double a = (box.minimum[axis] - origin) / direction;
			const double b = (box.maximum[axis] - origin) / direction;
			interval.enter = max(interval.enter, min(a, b));
			interval.exit = min(interval.exit, max(a, b));
			if (interval.enter > interval.exit) {
				return std::nullopt;
			}
		}
		return interval;
	}

	template <std::size_t N>
	    requires(N == 2 || N == 3)
	bool Ball<N>::isValid() const noexcept {
		return detail::finite(center) && isFinite(radius) && radius >= 0.0F;
	}

	template <std::size_t N>
	    requires(N == 2 || N == 3)
	bool Ball<N>::contains(Vector<float, N> point) const noexcept {
		return isValid() && distanceSquared(widen(point), widen(center)) <= double(radius) * radius;
	}

	template <std::size_t N>
	    requires(N == 2 || N == 3)
	Vector<float, N> Ball<N>::closestPoint(Vector<float, N> point) const noexcept {
		if (!isValid() || contains(point)) {
			return point;
		}
		const auto delta = widen(point) - widen(center);
		return narrow(widen(center) + normalize(delta) * double(radius));
	}

	template <std::size_t N>
	    requires(N == 2 || N == 3)
	double Ball<N>::distance(Vector<float, N> point) const noexcept {
		if (!isValid()) {
			return Infinity<double>;
		}
		return max(math::distance(widen(point), widen(center)) - radius, 0.0);
	}

	template <std::size_t N>
	    requires(N == 2 || N == 3)
	Box<float, N> Ball<N>::bounds() const noexcept {
		if (!isValid()) {
			return {Vector<float, N>(1.0F), {}};
		}
		const Vector<float, N> extent(radius);
		return {center - extent, center + extent};
	}

	template <std::size_t N>
	bool overlaps(const Ball<N>& a, const Ball<N>& b) noexcept {
		const double reach = double(a.radius) + b.radius;
		return a.isValid() && b.isValid() &&
		       distanceSquared(widen(a.center), widen(b.center)) <= reach * reach;
	}

	template <std::size_t N>
	bool overlaps(const Ball<N>& ball, const Box<float, N>& box) noexcept {
		return box.isValid() && ball.contains(box.closestPoint(ball.center));
	}

	template <std::size_t N>
	std::optional<RayInterval> intersect(const Ray<N>& ray, const Ball<N>& ball) noexcept {
		if (!finite(ray) || !ball.isValid()) {
			return std::nullopt;
		}
		if (ray.direction == Vector<float, N>{}) {
			return ball.contains(ray.origin) ? std::optional{RayInterval{}} : std::nullopt;
		}

		const auto offset = widen(ray.origin) - widen(ball.center);
		const auto direction = widen(ray.direction);
		const double squaredLength = lengthSquared(direction);
		const double middleNumerator = -dot(offset, direction);
		double perpendicularSquared;
		if constexpr (N == 2) {
			const double perpendicular = cross(offset, direction);
			perpendicularSquared = perpendicular * perpendicular;
		} else {
			perpendicularSquared = lengthSquared(cross(offset, direction));
		}

		// The discriminant in terms of perpendicular distance avoids
		// subtracting nearly equal terms for an origin far along the ray's
		// axis.
		const double radiusSquared = double(ball.radius) * ball.radius;
		const double discriminant = radiusSquared * squaredLength - perpendicularSquared;
		if (discriminant < 0.0) {
			return std::nullopt;
		}
		const double halfChordNumerator = sqrt(discriminant);
		const double exit = (middleNumerator + halfChordNumerator) / squaredLength;
		if (exit < 0.0) {
			return std::nullopt;
		}
		return RayInterval{max(0.0, (middleNumerator - halfChordNumerator) / squaredLength), exit};
	}

	std::optional<Plane> Plane::fromPointNormal(Vec3 point, Vec3 normal) noexcept {
		const auto unit = normalize(normal);
		if (!detail::finite(point) || unit == Vec3{}) {
			return std::nullopt;
		}
		Plane plane;
		plane.normal_ = unit;
		plane.offset_ = -dot(widen(unit), widen(point));
		return plane;
	}

	std::optional<Plane> Plane::fromPoints(Vec3 a, Vec3 b, Vec3 c) noexcept {
		return fromPointNormal(a,
		                       narrow(normalize(cross(widen(b) - widen(a), widen(c) - widen(a)))));
	}

	double Plane::signedDistance(Vec3 point) const noexcept {
		return dot(widen(normal_), widen(point)) + offset_;
	}

	double Plane::distance(Vec3 point) const noexcept {
		return abs(signedDistance(point));
	}

	bool Plane::contains(Vec3 point, double tolerance) const noexcept {
		return isFinite(tolerance) && distance(point) <= tolerance;
	}

	Vec3 Plane::closestPoint(Vec3 point) const noexcept {
		return narrow(widen(point) - widen(normal_) * signedDistance(point));
	}

	std::optional<double> intersect(const Ray3& ray, const Plane& plane) noexcept {
		if (!finite(ray)) {
			return std::nullopt;
		}
		const double separation = plane.signedDistance(ray.origin);
		if (separation == 0.0) {
			return 0.0;
		}
		const double rate = dot(widen(plane.normal()), widen(ray.direction));
		if (rate == 0.0) {
			return std::nullopt;
		}
		const double parameter = -separation / rate;
		return parameter >= 0.0 ? std::optional{parameter} : std::nullopt;
	}

	bool overlaps(const Sphere& sphere, const Plane& plane) noexcept {
		return sphere.isValid() && plane.distance(sphere.center) <= sphere.radius;
	}

#define LADYBYTE_INSTANTIATE_GEOMETRY(N)                                                           \
	template struct Ray<N>;                                                                        \
	template struct Ball<N>;                                                                       \
	template std::optional<RayInterval> intersect(const Ray<N>&, const Box<float, N>&) noexcept;   \
	template std::optional<RayInterval> intersect(const Ray<N>&, const Ball<N>&) noexcept;         \
	template bool overlaps(const Ball<N>&, const Ball<N>&) noexcept;                               \
	template bool overlaps(const Ball<N>&, const Box<float, N>&) noexcept;

	LADYBYTE_INSTANTIATE_GEOMETRY(2)
	LADYBYTE_INSTANTIATE_GEOMETRY(3)

#undef LADYBYTE_INSTANTIATE_GEOMETRY

}  // namespace ladybyte::math
