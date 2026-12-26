#pragma once
#include <charconv>
#include <cmath>
#include <locale>
#include <sstream>
#include <string_view>
#include <type_traits>

namespace ladybyte::css::detail {
  // Floating-point charconv has an iOS 16.3 deployment requirement on
  // Apple libc++. A classic-locale stream is available on iOS 15.
  template<class T>
  bool number(std::string_view text, T& result) {
    if constexpr (std::is_integral_v<T>) {
      const auto end = text.data() + text.size();
      auto [p, ec] = std::from_chars(text.data(), end, result);
      return ec == std::errc{} && p == end;
    } else {
      if (text.empty() || text.starts_with('+')) return false;
      std::istringstream input{std::string(text)};
      input.imbue(std::locale::classic());
      T parsed{};
      input >> std::noskipws >> parsed;
      if (input.fail() || !input.eof() || !std::isfinite(parsed)) return false;
      // Preserve out-of-range underflow rejection.
      if (parsed == 0) {
        const auto mantissa = text.substr(0, text.find_first_of("eE"));
        if (mantissa.find_first_of("123456789") != mantissa.npos) return false;
      }
      result = parsed;
      return true;
    }
  }
}
