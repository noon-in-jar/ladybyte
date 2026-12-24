# Internationalization

Set `LADYBYTE_BUILD_I18N=ON` for `ladybyte::i18n`. Enabling
`LADYBYTE_BUILD_L10N` includes it too. Both options default to off.
The C++23 module uses ICU4C 73 or newer with uc, i18n and data. Supply the
target's ICU installation to CMake when cross-compiling. ICU uses its own
installed data. Ladybyte does not initialize ICU from an LBP.

On Windows x64 with MSVC, if CMake cannot find a complete installation,
it fetches the checksum-pinned Unicode ICU4C 78.1 binary SDK. For offline
builds, set `FETCHCONTENT_SOURCE_DIR_LADYBYTE_ICU` to the extracted SDK root.
Add its `bin64` directory to the runtime `PATH` for applications and tests.
CMake prints this directory when using the fallback.

## Locale

Include `<ladybyte/i18n.h>`. Values own their strings. Input and output
text is UTF-8. Pass well-formed UTF-8 since ICU can replace malformed
sequences. Invalid arguments and ICU failures generally throw
`std::invalid_argument`. Factory failures can throw `std::runtime_error`.
Concurrent const operations are supported. Each thread retains its most
recent number and message formatter keyed by canonical locale and precision
or pattern. Other formatters and mutable calendars are local to the call.
Keep the ICU default time zone stable while using cached message date formats.

Construct a [Locale](api:i18n::Locale) from a BCP 47 tag with
`Locale("fa-IR-u-ca-persian-nu-latn")`. Read `tag()`,
`language()`, `region()`, `variant()`, `script()` and `rtl()`. Use
`displayName(in)` for a language picker. `system()` snapshots the ICU default,
which can differ from a platform application's preferred languages.
`available()` lists ICU locales. `match(supported)` uses ICU LocaleMatcher
without a default. An empty optional means there was no acceptable match.
Syntactically valid tags can still lack data and use ICU fallback.

Use `with("nu", "arabext")`, `with("hc", "h23")` or `with("ca", "gregory")`
to derive a locale. `preferences()` reports the calendar, numbering system,
hour cycle, measurement system, first weekday (Sunday is 1), minimum days
in the first week and weekend intervals in local milliseconds. Empty
intervals are workdays. ICU may resolve an unsupported preference to a default.

## Calendars and time zones

`Calendar::systems()` enumerates the installed ICU calendar types using
Unicode identifiers. Construct a Calendar from a locale, or supply a system
identifier or CalendarSystem enum before the locale. Use `gregory` for
Gregorian, `islamic-umalqura` for Umm al-Qura and `ethioaa` for Amete Alem.
Unknown explicit calendar types throw. Results follow the installed
[ICU calendar data and algorithms](https://unicode-org.github.io/icu/userguide/datetime/calendar/).
Observational dates, local religious rulings, historical cutovers and future
time-zone laws can disagree with calculated values.

- `Date{year, month, day}` uses ICU extended year and one-based **ordinal**
  month. Count inserted months. Do not copy a displayed month number or
  year of era into these fields. A Buddhist displayed year 2567 corresponds
  to extended year 2024. Keep each date with its source calendar.
- `inspect(date)` validates without rollover and reports era, year of era,
  weekday, week of year, month and year lengths and ICU leap flags.
  Leap-month flags follow each calendar's convention. Use ordinal months
  to distinguish inserted months even when ICU does not set that flag.
- `target.convert(date, source)` preserves the civil day by resolving and
  reading midnight in UTC. `add(date, Unit::Month, 1)` uses ICU field arithmetic.
- `Instant` is a system clock time point in milliseconds. `at(instant, zone)`
  returns a civil date. `resolve(date, timeSinceMidnight, zone, later)`
  rejects invalid times and gaps. In a repeated hour it picks the earlier
  occurrence unless `later` is true. Use explicit ICU time zone IDs.
- `format(date, pattern)` and `parse(text, pattern)` use ICU patterns and
  UTC. Parsing requires full consumption. Use `G` for eras, `MMMM` for
  month names and `EEEE` for weekdays. Display patterns can lose era or leap
  information. They are unsuitable for persistence.
- `format(instant, zone, pattern)` formats a zoned instant. Pass
  `locale.pattern("yMMMdjm")` to respect the locale's preferred hour cycle.
  `range(first, last, zone, skeleton)` takes an ICU skeleton directly.

## Numbers and text

`number(value, decimals)` defaults to ICU precision. `parseNumber(text)`
requires a complete number. `percent(0.25)` formats a quarter.
`currency(value, "EUR")` expects a three-letter uppercase code.
`measurement(value, "meter-per-second")` uses ICU unit identifiers.
`relative(-2, RelativeUnit::Day)` and `list(items)` produce localized text.

`plural(value)` returns a CLDR cardinal category. `message(pattern, args)`
uses ICU MessageFormat with strings, signed 64-bit integers, doubles and
instants. Use string keys including "0" for positional arguments. ICU
handles nested select, plural, ordinal, number and date expressions.
Date subformats use the ICU default zone. Supply preformatted strings for
explicit zones. Missing arguments can appear literally in the result.

`upper`, `lower` and `compare` use the locale. `segments` returns the pieces
between consecutive grapheme, word, line or sentence boundaries, including
whitespace. `normalizeNfc`, `properties` and `transliterate` use ICU Unicode
data. Rendering and shaping remain with the existing text module.
