#include <ladybyte/animation.h>

#include <catch2/catch_test_macros.hpp>
#include <limits>
using namespace ladybyte::animation;
using namespace std::chrono_literals;

TEST_CASE("Bezier inversion handles flat tangents and unrestricted ordinates") {
  auto curve = *Easing::cubicBezier(0, 1, 0, 1);
  CHECK(curve(-1) == 0);
  CHECK(curve(2) == 1);
  CHECK(curve(.125) == .875);
  CHECK(std::abs(curve(1e-90) / 3e-30 - 1) < 1e-12);
  CHECK(std::abs(Easing::ease()(.5) - .802403388) < 1e-8);
  CHECK(Easing::easeIn()(.5) < .5);
  CHECK(Easing::easeOut()(.5) > .5);
  CHECK(Easing::easeInOut()(.5) == .5);
  auto flat = *Easing::cubicBezier(1, 0, 0, 1);
  for (int i = 1; i <= 1000; ++i) {
    CHECK(flat(i / 1000.) >= flat((i - 1) / 1000.));
  }
  CHECK(flat(.500000001) - flat(.499999999) < .002);
  CHECK((*Easing::cubicBezier(0, -2, 1, 3))(.1) < 0);
  CHECK((*Easing::cubicBezier(0, -2, 1, 3))(.9) > 1);
  CHECK_FALSE(Easing::cubicBezier(-.1, 0, 1, 1));
  CHECK_FALSE(Easing::cubicBezier(0, 0, 1.1, 1));
  CHECK_FALSE(Easing::cubicBezier(0, 0, 1, std::numeric_limits<double>::infinity()));
}

TEST_CASE("Step boundaries and left limits") {
  CHECK_FALSE(Easing::steps(0));
  CHECK_FALSE(Easing::steps(1, Jump::None));
  auto hundred = *Easing::steps(100);
  CHECK(hundred(.29) == .29);
  CHECK(hundred(.29, true) == .28);
  CHECK(hundred(std::nextafter(.29, 0.)) == .28);
  auto end = *Easing::steps(4);
  CHECK(end(.25, true) == 0);
  CHECK(end(.25) == .25);
  CHECK(end(std::nextafter(.25, 0.)) == 0);
  CHECK(end(1, true) == .75);
  CHECK(end(1) == 1);
  CHECK((*Easing::steps(2, Jump::Start))(0) == .5);
  CHECK((*Easing::steps(2, Jump::None))(.5) == 1);
  CHECK((*Easing::steps(3, Jump::Both))(0) == .25);
}

TEST_CASE("Elapsed time is bounded independently of mixing") {
  CHECK(progress(-1ms, 0ms) == 0);
  CHECK(progress(0ms, 0ms) == 1);
  CHECK(progress(0ms, -1ms) == 1);
  CHECK(progress(250ms, 1s) == .25);
  CHECK(progress(2s, 1s) == 1);
  CHECK(interpolate(2, 4, 1.5) == 5);

  struct Point {
      double x;
  };

  CHECK(interpolate(Point{0},
          Point{4},
          .25,
          [](Point a, Point b, double t) {
            return Point{interpolate(a.x, b.x, t)};
          })
          .x
    == 1);
}
