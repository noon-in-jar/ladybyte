#pragma once
#include <ladybyte/animation/export.h>

#include <chrono>
#include <cmath>
#include <optional>

namespace ladybyte::animation {
  enum class Jump {
    Start,
    End,
    None,
    Both
  };

  /// Owned normalized timing function. Default construction gives linear timing.
  class LB_ANIMATION_API Easing {
    public:
      static std::optional<Easing> cubicBezier(double x1, double y1, double x2, double y2);
      static std::optional<Easing> steps(int count, Jump position = Jump::End);
      static Easing ease();
      static Easing easeIn();
      static Easing easeOut();
      static Easing easeInOut();
      /// Clamp input to [0,1]. Preserve overshoot. before selects the left side of a step.
      double operator()(double progress, bool before = false) const;

    private:
      enum class Kind {
        Linear,
        Cubic,
        Steps
      } kind_{};
      double x1_{}, y1_{}, x2_{}, y2_{};
      int count_{};
      Jump jump_{};
  };

  using Seconds = std::chrono::duration<double>;

  /// Elapsed relative to start (subtract any delay). Nonpositive duration finishes at start.
  constexpr double progress(Seconds elapsed, Seconds duration) {
    if (elapsed.count() < 0) {
      return 0;
    }
    if (elapsed >= duration) {
      return 1;
    }
    return elapsed / duration;
  }

  /// Unbounded weight. Supply a mixer for non-arithmetic types.
  template <class T, class Mix>
  constexpr T interpolate(const T& from, const T& to, double weight, Mix mix) {
    return mix(from, to, weight);
  }

  constexpr double interpolate(double from, double to, double weight) {
    return std::lerp(from, to, weight);
  }
}  // namespace ladybyte::animation
