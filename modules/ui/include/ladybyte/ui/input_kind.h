#pragma once
#include <chrono>
#include <string_view>

namespace ladybyte::ui {
  /// Value semantics for the shared single-line editor. Temporal values use ISO syntax.
  enum class InputKind { Text, Search, Email, Url, Telephone, Date, Time, Month, Week, LocalDateTime };
  constexpr std::string_view inputKindName(InputKind kind) {
    switch (kind) {
      case InputKind::Text: return "text";
      case InputKind::Search: return "search";
      case InputKind::Email: return "email";
      case InputKind::Url: return "url";
      case InputKind::Telephone: return "tel";
      case InputKind::Date: return "date";
      case InputKind::Time: return "time";
      case InputKind::Month: return "month";
      case InputKind::Week: return "week";
      case InputKind::LocalDateTime: return "datetime-local";
    }
    return {};
  }
  constexpr bool isTemporalInput(InputKind kind) {
    return kind == InputKind::Date || kind == InputKind::Time || kind == InputKind::Month
      || kind == InputKind::Week || kind == InputKind::LocalDateTime;
  }
  namespace detail {
    constexpr int inputDigits(std::string_view s) {
      if (s.empty() || s.size() > 4) return -1;
      int n = 0;
      for (char c : s) {
        if (c < '0' || c > '9') return -1;
        n = n * 10 + c - '0';
      }
      return n;
    }
    constexpr bool inputDate(std::string_view s) {
      using namespace std::chrono;
      if (s.size() != 10 || s[4] != '-' || s[7] != '-') return false;
      const auto y = inputDigits(s.substr(0,4)), m = inputDigits(s.substr(5,2)), d = inputDigits(s.substr(8,2));
      return y > 0 && m > 0 && d > 0
        && year_month_day{year{y}, month{unsigned(m)}, day{unsigned(d)}}.ok();
    }
    constexpr bool inputTime(std::string_view s) {
      if (s.size() != 5 || s[2] != ':') return false;
      const auto h = inputDigits(s.substr(0,2)), m = inputDigits(s.substr(3,2));
      return h >= 0 && h < 24 && m >= 0 && m < 60;
    }
    constexpr bool inputWeek(std::string_view s) {
      using namespace std::chrono;
      if (s.size() != 8 || s.substr(4,2) != "-W") return false;
      const auto y = inputDigits(s.substr(0,4)), w = inputDigits(s.substr(6,2));
      if (y <= 0 || w < 1 || w > 53) return false;
      const auto first = weekday{sys_days{year{y}/January/1}};
      const bool longYear = first == Thursday || (first == Wednesday && year{y}.is_leap());
      return w <= 52 || longYear;
    }
    constexpr bool inputEmail(std::string_view s) {
      const auto at = s.find('@');
      if (at == s.npos || at == 0 || at + 1 == s.size()) return false;
      constexpr std::string_view specials = ".!#$%&'*+-/=?^_`{|}~";
      auto alnum = [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
      };
      for (char c : s.substr(0,at)) if (!alnum(c) && !specials.contains(c)) return false;
      auto domain = s.substr(at+1);
      while (!domain.empty()) {
        auto sep = domain.find('.');
        auto label = domain.substr(0,sep);
        if (label.empty() || label.size() > 63 || !alnum(label.front()) || !alnum(label.back())) return false;
        for (char c : label) if (!alnum(c) && c != '-') return false;
        if (sep == domain.npos) return true;
        domain.remove_prefix(sep+1);
      }
      return false;
    }
    constexpr bool inputUrl(std::string_view s) {
      const auto colon = s.find(':');
      if (colon == s.npos || colon == 0 || colon + 1 == s.size()) return false;
      auto letter = [](char c){ return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); };
      if (!letter(s.front())) return false;
      for (char c : s.substr(1,colon-1))
        if (!letter(c) && !(c >= '0' && c <= '9') && c != '+' && c != '-' && c != '.') return false;
      for (unsigned char c : s) if (c <= 32 || c == 127) return false;
      return true;
    }
  }
  /// Syntax check only. Temporal inputs use four-digit civil years and minute precision.
  constexpr bool validInputValue(InputKind kind, std::string_view value, bool required = false) {
    if (inputKindName(kind).empty()) return false;
    if (value.empty()) return !required;
    switch (kind) {
      case InputKind::Email: return detail::inputEmail(value);
      case InputKind::Url: return detail::inputUrl(value);
      case InputKind::Date: return detail::inputDate(value);
      case InputKind::Time: return detail::inputTime(value);
      case InputKind::Month: return value.size() == 7 && value[4] == '-'
        && detail::inputDigits(value.substr(0,4)) > 0
        && detail::inputDigits(value.substr(5,2)) > 0 && detail::inputDigits(value.substr(5,2)) <= 12;
      case InputKind::Week: return detail::inputWeek(value);
      case InputKind::LocalDateTime: return value.size() == 16 && value[10] == 'T'
        && detail::inputDate(value.substr(0,10)) && detail::inputTime(value.substr(11,5));
      default: return true;
    }
  }
}
