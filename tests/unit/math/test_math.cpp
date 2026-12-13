#include <ladybyte/math.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <limits>
#include <type_traits>

using namespace ladybyte::math;
using Catch::Approx;

static_assert(std::is_trivially_copyable_v<Vec3>);
static_assert(std::is_trivially_copyable_v<IVec4>);
static_assert(std::is_trivially_copyable_v<UVec2>);
static_assert(std::is_trivially_copyable_v<DMat4>);
static_assert(std::is_standard_layout_v<Quat>);
static_assert(std::is_trivially_copyable_v<Quat>);
static_assert(std::is_trivially_copyable_v<Transform3D>);
static_assert(std::is_trivially_copyable_v<Plane>);
static_assert(!std::is_constructible_v<Radians, Degrees>);
static_assert(!std::is_convertible_v<float, Radians>);
static_assert(Vec4{}.w() == 0.0F);
static_assert(Mat4{}(3, 3) == 1.0F);
static_assert(Quat{}.w == 1.0F);

template<class T>
concept CanNormalize = requires(T value) { normalize(value); };
static_assert(!CanNormalize<IVec3>);
static_assert(!CanNormalize<UVec4>);

TEST_CASE("Scalar operations preserve expected ranges and precision",
		  "[math]") {
	CHECK(ladybyte::math::abs(-3.0F) == 3.0F);
	CHECK(ladybyte::math::abs(std::numeric_limits<int>::min()) ==
		  static_cast<unsigned>(std::numeric_limits<int>::max()) + 1U);
	CHECK(min(3, 7) == 3);
	CHECK(max(3, 7) == 7);
	CHECK(clamp(-2, -1, 1) == -1);
	CHECK(saturate(1.2F) == 1.0F);
	CHECK(sign(-3) == -1);
	CHECK(sign(0U) == 0);
	CHECK(ladybyte::math::floor(-1.25) == -2.0);
	CHECK(ladybyte::math::ceil(-1.25) == -1.0);
	CHECK(ladybyte::math::round(-1.5) == -2.0);
	CHECK(ladybyte::math::trunc(-1.5) == -1.0);
	CHECK(fract(-1.25) == 0.75);
	CHECK(mod(-5.0, 3.0) == 1.0);
	CHECK(mod(5.0, -3.0) == -1.0);
	CHECK(ladybyte::math::sqrt(49.0) == 7.0);
	CHECK(inverseSqrt(16.0) == 0.25);
	CHECK(ladybyte::math::pow(2.0, 5.0) == 32.0);
	CHECK(ladybyte::math::exp(1.0) == Approx(E<double>));
	CHECK(ladybyte::math::log(E<double>) == Approx(1.0));
	CHECK(ladybyte::math::log2(8.0) == 3.0);
	CHECK(ladybyte::math::sin(HalfPi<double>) == Approx(1.0));
	CHECK(ladybyte::math::cos(Pi<double>) == Approx(-1.0));
	CHECK(ladybyte::math::tan(Pi<double> / 4.0) == Approx(1.0));
	CHECK(ladybyte::math::asin(1.0) == Approx(HalfPi<double>));
	CHECK(ladybyte::math::acos(-1.0) == Approx(Pi<double>));
	CHECK(ladybyte::math::atan(1.0) == Approx(Pi<double> / 4.0));
	CHECK(ladybyte::math::atan2(1.0, -1.0) == Approx(3.0 * Pi<double> / 4.0));
	CHECK(ladybyte::math::lerp(2.0, 6.0, 0.25) == 3.0);
	CHECK(inverseLerp(2.0, 6.0, 3.0) == 0.25);
	CHECK(remap(2.0, 6.0, -4.0, 4.0, 3.0) == -2.0);
	CHECK(smoothstep(0.0, 1.0, 0.25) == 0.15625);
	CHECK(isNaN(inverseLerp(1.0, 1.0, 0.0)));
	CHECK(isNaN(mod(1.0, 0.0)));
	CHECK(isInfinity(Infinity<double>));
	CHECK_FALSE(isFinite(Infinity<double>));
	CHECK(approximatelyEqual(Infinity<double>, Infinity<double>));
	CHECK_FALSE(approximatelyEqual(Infinity<double>, -Infinity<double>));
	CHECK_FALSE(approximatelyEqual(mod(1.0, 0.0), mod(1.0, 0.0)));
	CHECK_FALSE(approximatelyEqual(1.0, 1.0 + 1e-10));
	CHECK(approximatelyEqual(1e20, 1e20 + 1e5));
}

TEST_CASE("Angles use explicit units and shortest paths", "[math]") {
	CHECK(toRadians(Degrees{180.0F}).value == Approx(Pi<>));
	CHECK(toDegrees(DRadians{Pi<double>}).value == Approx(180.0));
	CHECK(wrap(Degrees{-15.0F}).value == 345.0F);
	CHECK(normalize(Degrees{180.0F}).value == -180.0F);
	CHECK(shortestAngularDistance(DDegrees{350.0}, DDegrees{10.0}).value ==
		  20.0);
	CHECK(lerp(Degrees{350.0F}, Degrees{10.0F}, 0.5F).value == 0.0F);
	CHECK(normalize(DRadians{1e-100}).value == 1e-100);
	CHECK(isNaN(wrap(Radians{Infinity<>}).value));
}

TEST_CASE("Vectors support component arithmetic and geometric queries",
		  "[math]") {
	Vec3 a{1, 2, 3};
	a += Vec3::right();
	a.z() = 4;
	CHECK(a == Vec3{2, 2, 4});
	CHECK(a * Vec3{3, 2, 1} == Vec3{6, 4, 4});
	CHECK(a / 2.0F == Vec3{1, 1, 2});
	CHECK(min(a, Vec3{1, 2, 9}) == Vec3{1, 2, 4});
	CHECK(max(a, Vec3{1, 2, 9}) == Vec3{2, 2, 9});
	CHECK(dot(a, Vec3::up()) == 2.0F);
	CHECK(cross(Vec3::right(), Vec3::up()) == Vec3::backward());
	CHECK(cross(Vec2::right(), Vec2::up()) == 1.0F);
	CHECK(lengthSquared(DVec4{1, 2, 2, 4}) == 25.0);
	CHECK(distance(Vec2{1, 2}, Vec2{4, 6}) == Approx(5.0F));
	CHECK(distanceSquared(Vec2{1, 2}, Vec2{4, 6}) == 25.0F);
	CHECK(approximatelyEqual(normalize(Vec2{3, 4}), Vec2{0.6F, 0.8F}));
	CHECK(normalizeSafe(Vec3{}, Vec3::forward()) == Vec3::forward());
	CHECK(normalizeSafe(Vec2{0.1F, 0.0F}, Vec2::up(), 0.2F) == Vec2::up());
	CHECK(normalize(Vec3{Infinity<>, 0, 0}) == Vec3{});
	CHECK(normalize(DVec2{1e-300, 0}) == DVec2::right());
	CHECK(normalize(DVec3{1e300, 0, 0}) == DVec3::right());
	CHECK(project(a, Vec3{0, 8, 0}) == Vec3{0, 2, 0});
	CHECK(reject(a, Vec3::up()) == Vec3{2, 0, 4});
	CHECK(reflect(Vec2{1, -1}, Vec2::up()) == Vec2{1, 1});
	CHECK(refract(Vec2::down(), Vec2::up(), 0.5F) == Vec2::down());
	CHECK(refract(Vec2::right(), Vec2::up(), 2.0F) == Vec2{});
	CHECK(lerp(Vec3{}, Vec3::one(), 0.5F) == Vec3(0.5F));

	constexpr auto low	= std::numeric_limits<std::int32_t>::min();
	constexpr auto high = std::numeric_limits<std::int32_t>::max();
	CHECK(IVec2{high, low} + IVec2{1, -1} == IVec2{low, high});
	CHECK(IVec2{low, 1} / IVec2{-1, 0} == IVec2{low, 0});
	CHECK(UVec3{2, 4, 9} / UVec3{1, 0, 3} == UVec3{2, 0, 3});
}

TEST_CASE("Matrices use column storage and checked inverses", "[math]") {
	const Mat2 matrix({Vec2{1, 3}, Vec2{2, 4}});
	CHECK(matrix(0, 1) == 2.0F);
	CHECK(matrix * Vec2{2, 1} == Vec2{4, 10});
	CHECK(transpose(matrix)[1] == Vec2{3, 4});
	CHECK(determinant(matrix) == -2.0F);
	const auto checked = tryInverse(matrix);
	REQUIRE(checked);
	CHECK(approximatelyEqual(matrix * *checked, Mat2{}));
	CHECK(approximatelyEqual(*checked, inverse(matrix)));
	CHECK_FALSE(tryInverse(Mat3::zero()));
	CHECK_FALSE(tryInverse(Mat2({Vec2{1, 2}, Vec2{2, 4}})));
	CHECK_FALSE(tryInverse(Mat2{Infinity<>}));
	CHECK_FALSE(tryInverse(Mat2{}, -1.0F));
	CHECK_FALSE(tryInverse(Mat2({Vec2{1, 0}, Vec2{1, 1e-6F}}), 1e-5F));

	const auto scale	   = scalingMatrix(DVec3{1e-200, 1e200, 2.0});
	const auto invertScale = tryInverse(scale);
	REQUIRE(invertScale);
	CHECK(approximatelyEqual(scale * *invertScale, DMat4{}));
	CHECK(approximatelyEqual(
		transformDirection(
			rotationMatrix(DVec3::up(), DRadians{HalfPi<double>}),
			DVec3::forward()),
		DVec3::left()));
}

TEST_CASE("Projection is right-handed with zero-to-one depth", "[math]") {
	const auto perspective =
		perspectiveRH_ZO(Radians{HalfPi<>}, 2.0F, 1.0F, 5.0F);
	REQUIRE(perspective);
	const auto nearPoint = projectPoint(*perspective, Vec3{2, 1, -1});
	const auto farPoint	 = projectPoint(*perspective, Vec3{0, 0, -5});
	REQUIRE(nearPoint);
	REQUIRE(farPoint);
	CHECK(approximatelyEqual(*nearPoint, Vec3{1, 1, 0}));
	CHECK(approximatelyEqual(*farPoint, Vec3{0, 0, 1}));
	CHECK_FALSE(projectPoint(*perspective, Vec3{}));
	CHECK_FALSE(perspectiveRH_ZO(Radians{}, 2.0F, 1.0F, 5.0F));
	CHECK_FALSE(perspectiveRH_ZO(Radians{Pi<>}, 2.0F, 1.0F, 5.0F));
	CHECK_FALSE(perspectiveRH_ZO(Radians{HalfPi<>}, 0.0F, 1.0F, 5.0F));
	CHECK_FALSE(perspectiveRH_ZO(Radians{HalfPi<>}, 2.0F, 5.0F, 5.0F));
	CHECK(perspectiveRH_ZO(Radians{HalfPi<>}, Epsilon<>, 1.0F, 5.0F));

	const auto ortho = orthographicRH_ZO(-2.0, 2.0, 1.0, -1.0, 0.0, 4.0);
	REQUIRE(ortho);
	CHECK(approximatelyEqual(transformPoint(*ortho, DVec3{2, 1, -4}),
							 DVec3{1, -1, 1}));
	CHECK_FALSE(orthographicRH_ZO(2.0, 2.0, -1.0, 1.0, 0.0, 4.0));

	const Vec3 eye{1, 2, 3};
	const auto view = lookAtRH(eye, eye + Vec3::forward(), Vec3::up());
	REQUIRE(view);
	CHECK(transformPoint(*view, eye) == Vec3{});
	CHECK(transformPoint(*view, eye + Vec3::forward()) == Vec3::forward());
	CHECK_FALSE(lookAtRH(eye, eye, Vec3::up()));
	CHECK_FALSE(lookAtRH(eye, eye + Vec3::up(), Vec3::up()));
}

TEST_CASE(
	"Quaternion rotations and interpolation agree with matrix conventions",
	"[math]") {
	const auto quarter = Quat::fromAxisAngle(Vec3::up(), Radians{HalfPi<>});
	CHECK(approximatelyEqual(rotate(quarter, Vec3::forward()), Vec3::left()));
	CHECK(approximatelyEqual(
		transformDirection(quarter.toMat4(), Vec3::forward()), Vec3::left()));
	CHECK(angularDistance(Quat::fromMatrix(quarter.toMat3()), quarter).value ==
		  Approx(0.0F).margin(1e-6F));
	CHECK(angularDistance(quarter * inverse(quarter), Quat{}).value ==
		  Approx(0.0F).margin(1e-6F));
	CHECK(approximatelyEqual(
		rotate(Quat::fromDirections(Vec3::right(), Vec3::left()),
			   Vec3::right()),
		Vec3::left()));
	CHECK(Quat::fromDirections(Vec3{}, Vec3::left()) == Quat{});
	CHECK(normalize(Quat{0, 0, 0, 0}) == Quat{});

	const DRadians angle{HalfPi<double>};
	const auto	   xyz = DQuat::fromEulerXYZ(angle, angle, DRadians{});
	CHECK(approximatelyEqual(rotate(xyz, DVec3::up()), DVec3::right()));
	const auto halfway = slerp(Quat{}, quarter, 0.5F);
	CHECK(angularDistance(Quat{}, halfway).value == Approx(Pi<> / 4.0F));
	CHECK(angularDistance(Quat{}, nlerp(Quat{}, quarter, 0.5F)).value ==
		  Approx(Pi<> / 4.0F));
	const auto oppositeSign =
		Quat{-quarter.x, -quarter.y, -quarter.z, -quarter.w};
	CHECK(angularDistance(slerp(quarter, oppositeSign, 0.5F), quarter).value ==
		  Approx(0.0F).margin(1e-6F));
	CHECK(lerp(Quat{}, quarter, 0.0F) == Quat{});
}

TEST_CASE("Transform composition retains shear and affine inverses", "[math]") {
	const Transform2D outer{Vec2{4, 5}, Radians{}, Vec2{2, 1}};
	const Transform2D inner{Vec2{1, 2}, Radians{Pi<> / 4}, Vec2::one()};
	const Vec2		  point{2, 3};
	const Mat3		  composite = compose(outer, inner);
	CHECK(approximatelyEqual(
		transformPoint(composite, point),
		transformPoint(outer, transformPoint(inner, point))));
	CHECK_FALSE(
		approximatelyEqual(dot(transformDirection(composite, Vec2::right()),
							   transformDirection(composite, Vec2::up())),
						   0.0F));
	const auto inverted = tryInverse(composite);
	REQUIRE(inverted);
	CHECK(approximatelyEqual(
		transformPoint(*inverted, transformPoint(composite, point)), point));

	const Transform3D object{Vec3{7, 8, 9},
							 Quat::fromAxisAngle(Vec3::up(), Radians{HalfPi<>}),
							 Vec3{2, 3, 4}};
	CHECK(approximatelyEqual(transformDirection(object, Vec3::forward()),
							 Vec3{-4, 0, 0}));
	CHECK(approximatelyEqual(transformPoint(object, Vec3::forward()),
							 Vec3{3, 8, 9}));
	REQUIRE(tryInverse(object));
	CHECK_FALSE(tryInverse(Transform3D{Vec3{}, Quat{}, Vec3{1, 0, 1}}));
}

TEST_CASE("Geometry uses closed sets and forward ray intervals", "[math]") {
	const RectI pixels{{-4, -2}, {7, 9}};
	CHECK(pixels.center() == DVec2{1.5, 3.5});
	CHECK(pixels.size() == DVec2{11, 11});
	CHECK(pixels.contains({7, 9}));
	CHECK(pixels.closestPoint({-6, 12}) == IVec2{-4, 9});
	CHECK(pixels.distance({-7, 13}) == Approx(5.0));
	const Rect box2{{0, 0}, {2, 2}};
	CHECK(overlaps(box2, Rect{{2, 2}, {3, 3}}));
	CHECK_FALSE(overlaps(box2, Rect{{3, 3}, {2, 2}}));
	CHECK_FALSE(box2.contains({std::numeric_limits<float>::quiet_NaN(), 1}));
	const auto slab = intersect(Ray2{{-2, 1}, {2, 0}}, box2);
	REQUIRE(slab);
	CHECK(slab->enter == 1.0);
	CHECK(slab->exit == 2.0);
	CHECK_FALSE(intersect(Ray2{{-2, 3}, {2, 0}}, box2));
	REQUIRE(intersect(Ray2{{1, 1}, {}}, box2));
	CHECK_FALSE(intersect(Ray2{{-1, 1}, {}}, box2));

	const Circle circle{{1, 1}, 1};
	CHECK(circle.contains({1, 2}));
	CHECK(circle.closestPoint({3, 1}) == Vec2{2, 1});
	CHECK(circle.distance({3, 1}) == Approx(1.0));
	CHECK(circle.bounds() == box2);
	CHECK(overlaps(circle, Circle{{3, 1}, 1}));
	CHECK(overlaps(circle, Rect{{2, 1}, {4, 2}}));
	CHECK_FALSE(Circle{{}, -1}.contains({}));
	const auto tangent = intersect(Ray2{{-2, 2}, {1, 0}}, circle);
	REQUIRE(tangent);
	CHECK(tangent->enter == 3.0);
	CHECK(tangent->exit == 3.0);
	const auto inside = intersect(Ray3{{}, {0, 0, -2}}, Sphere{{}, 2});
	REQUIRE(inside);
	CHECK(inside->enter == 0.0);
	CHECK(inside->exit == 1.0);
	REQUIRE(intersect(Ray3{{-1, 0, 0}, {1, 0, 0}}, Sphere{}));
	CHECK_FALSE(intersect(Ray3{{-3, 0, 0}, {-1, 0, 0}}, Sphere{{}, 1}));
	CHECK(Ray3{{}, {2, 0, 0}}.closestPoint({3, 1, 0}) == Vec3{3, 0, 0});
	CHECK(Ray3{{}, {}}.distance({3, 4, 0}) == Approx(5.0));

	const auto plane = Plane::fromPoints({0, 2, 0}, {0, 2, 1}, {1, 2, 0});
	REQUIRE(plane);
	CHECK(plane->normal() == Vec3::up());
	CHECK(plane->signedDistance({0, 3, 0}) == Approx(1.0));
	CHECK(plane->closestPoint({4, -2, 4}) == Vec3{4, 2, 4});
	CHECK(plane->contains({4, 2, 4}));
	CHECK(overlaps(Sphere{{0, 1, 0}, 1}, *plane));
	const auto hit = intersect(Ray3{{0, 4, 0}, {0, -2, 0}}, *plane);
	REQUIRE(hit);
	CHECK(*hit == 1.0);
	CHECK_FALSE(intersect(Ray3{{0, 4, 0}, Vec3::right()}, *plane));
	CHECK(intersect(Ray3{{0, 2, 0}, Vec3::right()}, *plane) == 0.0);
	CHECK_FALSE(Plane::fromPointNormal({}, {}));
	CHECK_FALSE(Plane::fromPoints({}, {1, 0, 0}, {2, 0, 0}));
}
