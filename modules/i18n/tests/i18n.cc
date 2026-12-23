#include <ladybyte/i18n.h>

#include <catch2/catch_test_macros.hpp>
using namespace ladybyte::i18n;
using namespace std::chrono_literals;

namespace {
  const Locale en("en-US");
  const Calendar greg("gregory", en);
}  // namespace

TEST_CASE("ICU preserves locale tags and explicit UTF-8 lengths") {
  CHECK(en.tag() == "en-US");
  CHECK(en.with("ca", "gregory").tag() == "en-US-u-ca-gregory");
  CHECK(normalizeNfc(std::string("a\0b", 3)) == std::string("a\0b", 3));
}

TEST_CASE("ICU civil dates") {
  Calendar fa(CalendarSystem::Persian, en);
  CHECK(fa.convert({2024, 3, 20}, greg) == Date{1403, 1, 1});
  CHECK(fa.inspect({1399, 12, 30}).leapYear);
  CHECK_THROWS(fa.inspect({1400, 12, 30}));
  CHECK(fa.add({1399, 12, 30}, Unit::Day, 1) == Date{1400, 1, 1});
  CHECK(fa.parse("1403-01-01") == Date{1403, 1, 1});
  CHECK_THROWS(greg.parse("2023-02-29"));
  CHECK_THROWS(Calendar("fake", en));
  CHECK(Calendar("hebrew", en).inspect({5784, 1, 1}).monthsInYear == 13);
  Calendar chinese("chinese", en);
  CHECK(chinese.inspect(chinese.convert({2023, 3, 22}, greg)).leapMonth);
  CHECK(Calendar("japanese", en).format(Date{2019, 5, 1}, "G y") == "Reiwa 1");
  CHECK(Calendar("buddhist", en).format(Date{2024, 1, 1}, "y") == "2567");
  CHECK(Calendar("iso8601", en).inspect({2021, 1, 1}).week == 53);
  for (auto& id : Calendar::systems()) {
    CAPTURE(id);
    Calendar c(id, en);
    Date d{2024, 3, 20};
    CHECK(greg.convert(c.convert(d, greg), c) == d);
  }
}

TEST_CASE("Wall clock gaps and overlaps") {
  CHECK_THROWS(greg.resolve({2024, 3, 10}, 150min, "America/New_York"));
  CHECK(greg.resolve({2024, 11, 3}, 90min, "America/New_York", true)
      - greg.resolve({2024, 11, 3}, 90min, "America/New_York")
    == 1h);
  CHECK_THROWS(greg.at({}, "Invalid/Zone"));
}

TEST_CASE("ICU text and numbers") {
  CHECK_THROWS(Locale("bad_tag"));
  CHECK(Locale("fa-IR").rtl());
  CHECK(en.with("nu", "arabext").number(12) == "۱۲");
  CHECK(en.currency(1, "USD") == "$1.00");
  CHECK(en.percent(.25) == "25%");
  CHECK(en.plural(2) == "other");
  CHECK(normalizeNfc("e\u0301") == "é");
  CHECK(en.message("{n, plural, one {one} other {# things}}", {{"n", int64_t(2)}}) == "2 things");
  CHECK(en.match({Locale("en-GB")}) == Locale("en-GB"));
  CHECK_FALSE(Locale("zh-Hant").match({Locale("zh-Hans")}));
}

TEST_CASE("ICU preferences and boundaries") {
  CHECK(en.preferences().hourCycle == "h12");
  CHECK(en.preferences().firstDay == 1);
  CHECK(en.preferences().weekend[0].second == 86400000);
  CHECK(en.with("hc", "h23").pattern("jm").find("H") != std::string::npos);
  CHECK(en.relative(-2, RelativeUnit::Day) == "2 days ago");
  CHECK(en.measurement(2, "meter").find("m") != std::string::npos);
  CHECK(en.segments("e\u0301x", Boundary::Grapheme).size() == 2);
  CHECK(en.parseNumber("1,234.5") == 1234.5);
  CHECK_THROWS(en.parseNumber("12x"));
  CHECK_FALSE(greg.range({}, Instant(48h), "UTC", "yMMMd").empty());
}

TEST_CASE("Formatter cache keys include locale, precision and pattern") {
  CHECK(en.number(1, 2) == "1.00");
  CHECK(Locale("de-DE").number(1, 2) == "1,00");
  CHECK(en.number(1) == "1");
  CHECK(en.message("{n}", {{"n", int64_t(2)}}) == "2");
  CHECK(en.message("Hello {who}", {{"who", std::string("World")}}) == "Hello World");
  CHECK_THROWS(en.message("{malformed", {}));
  CHECK(en.message("Hello {who}", {{"who", std::string("World")}}) == "Hello World");
  CHECK(properties(U'۳').decimalDigit);
  CHECK_THROWS(properties(0xd800));
  CHECK(transliterate("café", "Latin-ASCII") == "cafe");
}
