#pragma once
#include <ladybyte/i18n/export.h>

#include <array>
#include <chrono>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace ladybyte::i18n {
  using Instant = std::chrono::sys_time<std::chrono::milliseconds>;
  using Arguments = std::map<std::string, std::variant<std::string, int64_t, double, Instant>>;

  enum class RelativeUnit {
    Second,
    Minute,
    Hour,
    Day,
    Week,
    Month,
    Year
  };
  enum class Boundary {
    Grapheme,
    Word,
    Line,
    Sentence
  };

  struct Preferences {
      std::string calendar, numbering, hourCycle, measurement;
      int firstDay, minimumDays;
      /// Local millisecond intervals, Sunday first. Empty on workdays.
      std::array<std::pair<int, int>, 7> weekend{};
  };

  /// Immutable BCP 47 preferences. Invalid tags and ICU errors throw.
  class LB_I18N_API Locale {
      std::string id_;

    public:
      explicit Locale(std::string tag);
      static Locale system();
      static std::vector<std::string> available();

      const std::string& tag() const {
        return id_;
      }

      bool operator==(const Locale&) const = default;
      std::string language() const;
      std::string region() const;
      std::string script() const;
      std::string variant() const;
      bool rtl() const;
      std::string displayName(const Locale& in) const;
      /// Return a copy with a Unicode locale keyword, e.g. nu, hc or ca.
      Locale with(std::string key, std::string value) const;
      std::optional<Locale> match(const std::vector<Locale>& supported) const;
      Preferences preferences() const;
      std::string measurement(double value, std::string unit) const;
      std::string relative(double value, RelativeUnit unit) const;
      std::vector<std::string> segments(std::string text, Boundary kind) const;
      double parseNumber(std::string text) const;
      /// Resolve a locale-aware date/time skeleton, e.g. yMMMdjm.
      std::string pattern(std::string skeleton) const;
      std::string number(double value, int decimals = -1) const;
      std::string currency(double value, std::string iso) const;
      std::string percent(double fraction) const;
      std::string plural(double value) const;
      std::string message(std::string pattern, const Arguments& arguments) const;
      std::string upper(std::string text) const;
      std::string lower(std::string text) const;
      int compare(std::string left, std::string right) const;
      std::string list(const std::vector<std::string>& items) const;
  };

  struct CharacterProperties {
      bool alphabetic, decimalDigit, whitespace, emoji;
  };

  /// Inspect one Unicode scalar. Surrogates and out-of-range values throw.
  LB_I18N_API CharacterProperties properties(char32_t cp);
  /// Apply a registered ICU transform by ID.
  LB_I18N_API std::string transliterate(std::string text, std::string id);
  LB_I18N_API std::string normalizeNfc(std::string text);

  /// Extended year and one-based ordinal month (including inserted months).
  struct Date {
      int year, month, day;
      bool operator==(const Date&) const = default;
  };

  struct DateInfo {
      Date date;
      int era, yearOfEra, weekday, week, daysInMonth, monthsInYear, daysInYear;
      bool leapYear, leapMonth;
  };
  enum class Unit {
    Day,
    Month,
    Year
  };
  enum class CalendarSystem {
    Gregorian,
    Persian,
    Islamic,
    Hebrew,
    Chinese,
    Japanese,
    Iso8601
  };

  /// Civil operations always use UTC. Instant operations use an explicit zone.
  class LB_I18N_API Calendar {
      Locale locale_;

    public:
      explicit Calendar(Locale locale);
      Calendar(std::string system, Locale locale);
      Calendar(CalendarSystem system, Locale locale);
      static std::vector<std::string> systems();
      std::string range(Instant first, Instant last, std::string zone, std::string skeleton) const;
      DateInfo inspect(Date date) const;
      Date add(Date date, Unit unit, int amount) const;
      Date convert(Date date, const Calendar& source) const;
      Date at(Instant instant, std::string zone) const;
      Instant resolve(Date date,
        std::chrono::milliseconds sinceMidnight,
        std::string zone,
        bool later = false) const;
      std::string format(Date date, std::string pattern = "yyyy-MM-dd") const;
      Date parse(std::string text, std::string pattern = "yyyy-MM-dd") const;
      std::string format(Instant instant, std::string zone, std::string pattern) const;
  };
}  // namespace ladybyte::i18n
