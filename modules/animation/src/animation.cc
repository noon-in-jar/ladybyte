#include <ladybyte/animation.h>

#include <algorithm>

namespace ladybyte::animation {
  std::optional<Easing> Easing::cubicBezier(double x1, double y1, double x2, double y2) {
    if (!(0 <= x1 && x1 <= 1 && 0 <= x2 && x2 <= 1 && std::isfinite(y1) && std::isfinite(y2))) {
      return {};
    }
    Easing e;
    e.kind_ = Kind::Cubic;
    e.x1_ = x1;
    e.y1_ = y1;
    e.x2_ = x2;
    e.y2_ = y2;
    return e;
  }

  Easing Easing::ease() {
    return *cubicBezier(.25, .1, .25, 1);
  }

  Easing Easing::easeIn() {
    return *cubicBezier(.42, 0, 1, 1);
  }

  Easing Easing::easeOut() {
    return *cubicBezier(0, 0, .58, 1);
  }

  Easing Easing::easeInOut() {
    return *cubicBezier(.42, 0, .58, 1);
  }

  std::optional<Easing> Easing::steps(int count, Jump position) {
    if (count < 1 || (position == Jump::None && count < 2) || position < Jump::Start
      || position > Jump::Both) {
      return {};
    }
    Easing e;
    e.kind_ = Kind::Steps;
    e.count_ = count;
    e.jump_ = position;
    return e;
  }

  double Easing::operator()(double input, bool before) const {
    const double x = std::clamp(input, 0., 1.);
    if (kind_ == Kind::Steps) {
      // Compare against the representable boundary, since (29.0 / 100) * 100
      // can round below 29, and the previous input can round up to a jump.
      const double nearest = std::round(x * count_);
      const double boundary = nearest / count_;
      double step = nearest;
      if (x < boundary || (before && x == boundary)) {
        --step;
      }
      if (jump_ == Jump::Start || jump_ == Jump::Both) {
        ++step;
      }
      const double jumps = double(count_) + (jump_ == Jump::Both) - (jump_ == Jump::None);
      return std::clamp(step / jumps, 0., 1.);
    }
    if (kind_ == Kind::Linear || x == 0 || x == 1) {
      return x;
    }

    // De Casteljau evaluation and bracketed inversion avoid division by flat slopes.
    auto cubic = [](double a, double b, double t) {
      double mid = std::lerp(a, b, t);
      return std::lerp(std::lerp(a * t, mid, t), std::lerp(mid, std::lerp(b, 1., t), t), t);
    };
    double lo = 0, hi = 1;
    while (true) {
      double t = (lo + hi) * .5;
      double value = cubic(x1_, x2_, t);
      if (value == x || t == lo || t == hi) {
        break;
      }
      if (value < x) {
        lo = t;
      } else {
        hi = t;
      }
    }
    return cubic(y1_, y2_, (lo + hi) * .5);
  }
}  // namespace ladybyte::animation
