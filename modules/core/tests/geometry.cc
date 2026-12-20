#include <ladybyte/core/geometry.h>
#include <ladybyte/core/math/types.h>

#include <catch2/catch_test_macros.hpp>
#include <limits>
#include <numbers>
#include <stdexcept>

namespace ladybyte::core {
  TEST_CASE("Size equality compares both dimensions exactly") {
    const Size<float> size{2, 3};
    CHECK((size == Size<float>{2, 3}));
    CHECK((size != Size<float>{2.5f, 3}));
    CHECK((size != Size<float>{2, 4}));
  }

  TEST_CASE("A rectangle needs two positive dimensions to be nonempty") {
    CHECK(Rect<int>{}.empty());
    CHECK((Rect<int>{0, 0, -1, 2}.empty()));
    CHECK((Rect<unsigned>{0, 0, 1, 0}.empty()));
    CHECK((Rect<float>{0, 0, 1, std::numeric_limits<float>::quiet_NaN()}.empty()));
    CHECK_FALSE((Rect<float>{-4, -2, 0.5f, 1}.empty()));
  }

  TEST_CASE("Rect includes its top and left edges only") {
    const Rect<float> rect{-1.5f, 2, 4, 3};
    CHECK(rect.contains(math::Vec2{-1.5f, 2}));
    CHECK(rect.contains({0, 4}));
    CHECK_FALSE(rect.contains({2.5f, 4}));
    CHECK_FALSE(rect.contains({0, 5}));
    CHECK_FALSE(rect.contains({-2, 3}));
    CHECK_FALSE(rect.contains({0, 1}));
  }

  TEST_CASE("Integer rectangles handle empty and out-of-range extents") {
    const int max = std::numeric_limits<int>::max();
    const Rect<int> rect{max - 1, -2, 3, 5};
    CHECK(rect.contains(math::IVec2{max, 1}));
    CHECK_FALSE(rect.contains({0, 0}));
    CHECK_FALSE((Rect<int>{0, 0, -1, 2}.contains({0, 0})));
    CHECK_FALSE((Rect<unsigned>{0, 0, 2, 0}.contains({0, 0})));
  }

  TEST_CASE("Geometry defaults to zero dimensions and an identity transform") {
    const Size<int> size{};
    CHECK(size.width == 0);
    CHECK(size.height == 0);
    const Insets<float> padding{};
    CHECK(padding.left == 0);
    CHECK(padding.top == 0);
    CHECK(padding.right == 0);
    CHECK(padding.bottom == 0);
    CHECK(Transform2D{}.matrix() == math::Mat3(1));
    CHECK(Transform3D{}.matrix() == math::Mat4(1));
  }

  TEST_CASE("2D transforms scale and rotate before translating points only") {
    const Transform2DT<double> t{{5, 6}, std::numbers::pi / 2, {2, -3}};
    const math::DVec2 p{1, 2};
    CHECK(glm::distance(t.transform_vector(p), math::DVec2{6, 2}) < 1e-12);
    CHECK(glm::distance(t.transform_point(p), math::DVec2{11, 8}) < 1e-12);
    const auto local = t.inverse_matrix() * math::DVec3{11, 8, 1};
    CHECK(glm::distance(local, math::DVec3{p, 1}) < 1e-12);
  }

  TEST_CASE("3D transforms rotate scaled axes with a unit quaternion") {
    const auto rotation = glm::angleAxis(std::numbers::pi / 2, math::DVec3{1, 0, 0});
    const Transform3DT<double> t{{5, 6, 7}, rotation, {2, 3, 4}};
    const math::DVec3 p{1, 2, 3};
    CHECK(glm::distance(t.transform_vector(p), math::DVec3{2, -12, 6}) < 1e-12);
    CHECK(glm::distance(t.transform_point(p), math::DVec3{7, -6, 13}) < 1e-12);
    const auto local = t.inverse_matrix() * math::DVec4{7, -6, 13, 1};
    CHECK(glm::distance(local, math::DVec4{p, 1}) < 1e-12);
  }

  TEST_CASE("Zero scale permits forward transforms but has no inverse") {
    Transform2D flat;
    flat.scale.y = 0;
    CHECK(flat.transform_point({1, 2}) == math::Vec2(1, 0));
    CHECK_THROWS_AS(flat.inverse_matrix(), std::domain_error);
    Transform3D projected;
    projected.scale.z = 0;
    CHECK(projected.transform_vector({1, 2, 3}) == math::Vec3(1, 2, 0));
    CHECK_THROWS_AS(projected.inverse_matrix(), std::domain_error);
  }
}  // namespace ladybyte::core
