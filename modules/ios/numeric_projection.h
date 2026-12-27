#pragma once
#include <ladybyte/ui/contract.h>

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <locale>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>

namespace ladybyte::ui::ios_detail {
  // UIKit's slider/progress APIs take float values. Retain the C++ double
  // bounds and normalize the projection, avoiding overflowing those APIs.
  inline double fraction(Range range, double value) {
    const auto span = range.maximum - range.minimum;
    if (!(span > 0) || !std::isfinite(span)) return 0;
    return std::clamp((std::clamp(value, range.minimum, range.maximum) - range.minimum) / span, 0.0, 1.0);
  }

  // Match portable Slider's grid acceptance. A non-aligned maximum is not
  // a legal user step (programmatic setValue is still allowed there).
  inline std::optional<double> sliderValue(Range range, double position) {
    const auto span = range.maximum - range.minimum;
    if (!(span > 0) || !std::isfinite(span) || !(range.step > 0) || !std::isfinite(range.step)
        || !std::isfinite(position)) return {};
    const auto count = span / range.step;
    if (!std::isfinite(count)) return {};
    const auto maxStep = std::abs(count - std::round(count)) <= 1e-7
      ? std::round(count) : std::floor(count);
    const auto index = std::min(maxStep, std::round(std::clamp(position, 0.0, 1.0) * count));
    const auto value = std::clamp(std::fma(index, range.step, range.minimum), range.minimum, range.maximum);
    const auto steps = (value - range.minimum) / range.step;
    if (!std::isfinite(steps) || std::abs(steps - std::round(steps)) > 1e-7) return {};
    return value;
  }

  struct SliderEvent {
      int code; // 1 = input, 2 = change, 3 = commit of a preceding input
      double value;
  };

  /// A native UISlider sends continuous valueChanged followed by touch-up.
  /// Suppress duplicate onChange for an input that has already been sent.
  class SliderGesture {
    public:
      void reset() { lastInput_.reset(); }

      std::optional<SliderEvent> event(Range range, double current, float position, bool commit) {
        auto candidate = sliderValue(range, position);
        // Conversion to float can be lossy for very fine steps. When touch
        // ends at our own projected value, commit the exact preceding step.
        if (commit && lastInput_ && *lastInput_ == current
            && position == static_cast<float>(fraction(range, current)))
          candidate = lastInput_;
        if (!candidate) { reset(); return {}; }
        if (commit) {
          const bool precedingInput = lastInput_ && *lastInput_ == *candidate;
          reset();
          if (precedingInput) return SliderEvent{3, *candidate};
          if (*candidate != current) return SliderEvent{2, *candidate};
        } else if (*candidate != current && (!lastInput_ || *lastInput_ != *candidate)) {
          lastInput_ = *candidate;
          return SliderEvent{1, *candidate};
        }
        return {};
      }
    private:
      std::optional<double> lastInput_;
  };

  // The numeric editor uses the same ASCII decimal grammar as the Web
  // stepper. Floating-point charconv needs iOS 16.3; classic-locale streams
  // work on the existing iOS 15 deployment target.
  inline std::optional<double> parseDecimal(std::string_view text) {
    const auto original = text;
    if (text.starts_with('-')) text.remove_prefix(1);
    bool dot = false, digit = false, nonzero = false;
    for (char c : text) {
      if (c >= '0' && c <= '9') { digit = true; nonzero |= c != '0'; }
      else if (c == '.' && !dot) dot = true;
      else return {};
    }
    if (!digit) return {};
    std::istringstream input{std::string(original)};
    input.imbue(std::locale::classic());
    double number{};
    input >> std::noskipws >> number;
    if (input.fail() || !input.eof() || !std::isfinite(number) || (number == 0 && nonzero)) return {};
    return number;
  }

  // Use the SDL display precision. Unchanged display text is never
  // reparsed, so a rounded label cannot silently alter the exact model.
  inline std::string displayNumber(double number) {
    std::ostringstream result;
    result.imbue(std::locale::classic());
    result << std::setprecision(12) << number;
    return result.str();
  }
}  // namespace ladybyte::ui::ios_detail
