#include <ladybyte/math.h>

#if defined(GLM_VERSION) || defined(GLM_SETUP_INCLUDED)
#error GLM must stay private to Ladybyte Math
#endif

int main() {
	using namespace ladybyte::math;
	const Transform3D object{{1, 2, 3},
							 Quat::fromAxisAngle(Vec3::up(), Radians{HalfPi<>}),
							 {2, 1, 1}};
	const Vec3		  point	   = transformPoint(object, Vec3::right());
	const auto		  inverted = tryInverse(object);
	const auto hit = intersect(Ray3{point, Vec3::up()}, Sphere{{1, 5, 1}, 1});
	return inverted &&
				   approximatelyEqual(transformPoint(*inverted, point),
									  Vec3::right()) &&
				   hit && approximatelyEqual(hit->enter, 2.0, 1e-5)
			   ? 0
			   : 1;
}
