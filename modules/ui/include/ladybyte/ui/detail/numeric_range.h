#pragma once
#include <ladybyte/ui/contract.h>

#include <cmath>
#include <locale>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>

namespace ladybyte::ui::detail {
  /// One finite ASCII decimal grammar for SpinBox drafts and commits.
  /// Classic-locale streams preserve the existing iOS 15 deployment floor.
  inline std::optional<double> parseSpinDecimal(std::string_view text) {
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

  inline RangeConstraintState classifyRange(Range range, std::optional<double> candidate) {
    if (!candidate || !std::isfinite(*candidate) ||
        !(range.minimum < range.maximum) || !std::isfinite(range.maximum-range.minimum))
      return RangeConstraintState::None;
    return *candidate < range.minimum || *candidate > range.maximum
      ? RangeConstraintState::OutOfRange : RangeConstraintState::InRange;
  }
}
