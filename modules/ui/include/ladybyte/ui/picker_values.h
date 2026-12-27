#pragma once
#include <ladybyte/core/events/event.h>
#include <ladybyte/graphics/color.h>
#include <chrono>
#include <cstdint>
#include <stdexcept>

namespace ladybyte::ui {
  using graphics::Color;
  /// Committed color, with straight sRGB channels.
  struct ColorChanged final : core::Event {
    explicit ColorChanged(Color color) : value(color) {}
    Color value;
  };
  /// Committed civil date, independent of time zone.
  struct DateChanged final : core::Event {
    explicit DateChanged(std::chrono::year_month_day date) : value(date) {}
    std::chrono::year_month_day value;
  };
  namespace detail {
    constexpr bool validDate(std::chrono::year_month_day date) {
      return date.ok() && int(date.year()) >= 1 && int(date.year()) <= 9999;
    }
    constexpr int dateNumber(std::chrono::year_month_day date) {
      if (!validDate(date)) throw std::invalid_argument("Invalid calendar date");
      return int(date.year()) * 10000 + unsigned(date.month()) * 100 + unsigned(date.day());
    }
    constexpr std::chrono::year_month_day dateFromNumber(int value) {
      using namespace std::chrono;
      auto date = year{value/10000}/month{unsigned(value/100%100)}/day{unsigned(value%100)};
      if (!validDate(date)) throw std::invalid_argument("Invalid calendar date");
      return date;
    }
    constexpr std::uint32_t colorNumber(Color value) {
      return (std::uint32_t(value.red) << 24) | (std::uint32_t(value.green) << 16)
        | (std::uint32_t(value.blue) << 8) | value.alpha;
    }
    constexpr Color colorFromNumber(std::uint32_t value) {
      return Color{std::uint8_t(value >> 24), std::uint8_t(value >> 16),
        std::uint8_t(value >> 8), std::uint8_t(value)};
    }
  }
}
