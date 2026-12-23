#include <ladybyte/i18n.h>

#include <algorithm>
#include <memory>
#include <stdexcept>
#include <unicode/brkiter.h>
#include <unicode/calendar.h>
#include <unicode/coll.h>
#include <unicode/dtitvfmt.h>
#include <unicode/dtptngen.h>
#include <unicode/listformatter.h>
#include <unicode/localematcher.h>
#include <unicode/msgfmt.h>
#include <unicode/normalizer2.h>
#include <unicode/numberformatter.h>
#include <unicode/numsys.h>
#include <unicode/plurrule.h>
#include <unicode/reldatefmt.h>
#include <unicode/smpdtfmt.h>
#include <unicode/stringpiece.h>
#include <unicode/translit.h>
#include <unicode/uchar.h>
#include <unicode/ulocdata.h>

namespace ladybyte::i18n {
  namespace {
    using String = icu::UnicodeString;

    // MSVC Debug strings have a different layout from the release ICU DLL's
    // std::string. Pass the buffer and length across that boundary instead.
    icu::StringPiece piece(const std::string& s) {
      if (s.size() > INT32_MAX) {
        throw std::length_error("String exceeds ICU's length limit");
      }
      return {s.data(), static_cast<int32_t>(s.size())};
    }

    String u(const std::string& s) {
      return String::fromUTF8(piece(s));
    }

    std::string utf(const String& s) {
      std::string out;
      return s.toUTF8String(out);
    }

    void check(UErrorCode e) {
      if (U_FAILURE(e)) {
        throw std::invalid_argument(u_errorName(e));
      }
    }

    template <class T>
    auto own(T* p, const UErrorCode& e) {
      std::unique_ptr<T> value(p);
      check(e);
      if (!value) {
        throw std::runtime_error("ICU factory failed");
      }
      return value;
    }

    icu::Locale native(const Locale& l) {
      UErrorCode e{};
      auto result = icu::Locale::forLanguageTag(piece(l.tag()), e);
      check(e);
      return result;
    }

    std::string languageTag(const icu::Locale& l) {
      UErrorCode e{};
      auto result = l.toLanguageTag<std::string>(e);
      check(e);
      return result;
    }

    auto calendar(const Locale& l, const std::string& zone = "UTC") {
      auto tz = std::unique_ptr<icu::TimeZone>(icu::TimeZone::createTimeZone(u(zone)));
      if (*tz == icu::TimeZone::getUnknown()) {
        throw std::invalid_argument("Unknown time zone");
      }
      UErrorCode e{};
      auto c = own(icu::Calendar::createInstance(*tz, native(l), e), e);
      c->setLenient(false);
      return c;
    }

    Date read(const icu::Calendar& c) {
      UErrorCode e{};
      Date d{c.get(UCAL_EXTENDED_YEAR, e), c.get(UCAL_ORDINAL_MONTH, e) + 1, c.get(UCAL_DATE, e)};
      check(e);
      return d;
    }

    UDate timeOf(const icu::Calendar& c) {
      UErrorCode e{};
      auto t = c.getTime(e);
      check(e);
      return t;
    }

    auto civil(const Locale& l,
      Date d,
      const std::string& zone = "UTC",
      int ms = 0,
      bool later = false) {
      if (d.month < 1) {
        throw std::invalid_argument("Invalid month");
      }
      auto c = calendar(l, zone);
      c->clear();
      c->setRepeatedWallTimeOption(later ? UCAL_WALLTIME_LAST : UCAL_WALLTIME_FIRST);
      c->set(UCAL_EXTENDED_YEAR, d.year);
      c->set(UCAL_ORDINAL_MONTH, d.month - 1);
      c->set(UCAL_DATE, d.day);
      c->set(UCAL_MILLISECONDS_IN_DAY, ms);
      if (read(*c) != d) {
        throw std::invalid_argument("Invalid date");
      }
      return c;
    }
  }  // namespace

  Locale::Locale(std::string s)
    : id_(std::move(s)) {
    if (id_.empty() || id_.find('\0') != id_.npos) {
      throw std::invalid_argument("Invalid locale");
    }
    auto l = native(*this);
    UErrorCode e{};
    l.canonicalize(e);
    check(e);
    id_ = languageTag(l);
  }

  Locale Locale::system() {
    return Locale(languageTag(icu::Locale::getDefault()));
  }

  std::vector<std::string> Locale::available() {
    int32_t n;
    auto p = icu::Locale::getAvailableLocales(n);
    std::vector<std::string> out;
    for (int i = 0; i < n; ++i) {
      out.push_back(languageTag(p[i]));
    }
    return out;
  }

  std::string Locale::language() const {
    return native(*this).getLanguage();
  }

  std::string Locale::region() const {
    return native(*this).getCountry();
  }

  std::string Locale::script() const {
    return native(*this).getScript();
  }

  std::string Locale::variant() const {
    return native(*this).getVariant();
  }

  bool Locale::rtl() const {
    return native(*this).isRightToLeft();
  }

  std::string Locale::displayName(const Locale& in) const {
    String out;
    return utf(native(*this).getDisplayName(native(in), out));
  }

  Locale Locale::with(std::string key, std::string value) const {
    auto l = native(*this);
    UErrorCode e{};
    l.setUnicodeKeywordValue(piece(key), piece(value), e);
    check(e);
    return Locale(languageTag(l));
  }

  std::optional<Locale> Locale::match(const std::vector<Locale>& supported) const {
    icu::LocaleMatcher::Builder b;
    b.setNoDefaultLocale();
    for (auto& l : supported) {
      b.addSupportedLocale(native(l));
    }
    UErrorCode e{};
    auto matcher = b.build(e);
    check(e);
    auto best = matcher.getBestMatch(native(*this), e);
    check(e);
    if (best) {
      return Locale(languageTag(*best));
    }
    return {};
  }

  std::string Locale::number(double v, int decimals) const {
    if (decimals < -1 || decimals > 999) {
      throw std::invalid_argument("Invalid precision");
    }

    struct Cache {
        std::string tag;
        int decimals{};
        std::unique_ptr<icu::NumberFormat> formatter;
    };

    thread_local Cache last;
    if (last.tag != id_ || last.decimals != decimals) {
      UErrorCode e{};
      auto f = own(icu::NumberFormat::createInstance(native(*this), e), e);
      if (decimals >= 0) {
        f->setMaximumFractionDigits(decimals);
        f->setMinimumFractionDigits(decimals);
      }
      last = {id_, decimals, std::move(f)};
    }
    String out;
    return utf(last.formatter->format(v, out));
  }

  std::string Locale::currency(double v, std::string iso) const {
    if (iso.size() != 3 || iso.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ") != iso.npos) {
      throw std::invalid_argument("Invalid currency code");
    }
    UErrorCode e{};
    auto f = own(icu::NumberFormat::createCurrencyInstance(native(*this), e), e);
    f->setCurrency(u(iso).getTerminatedBuffer(), e);
    check(e);
    String out;
    return utf(f->format(v, out));
  }

  std::string Locale::percent(double v) const {
    UErrorCode e{};
    auto f = own(icu::NumberFormat::createPercentInstance(native(*this), e), e);
    String out;
    return utf(f->format(v, out));
  }

  std::string Locale::plural(double v) const {
    UErrorCode e{};
    return utf(own(icu::PluralRules::forLocale(native(*this), e), e)->select(v));
  }

  std::string Locale::message(std::string pattern, const Arguments& args) const {
    UErrorCode e{};

    struct Cache {
        std::string tag, pattern;
        std::unique_ptr<icu::MessageFormat> formatter;
    };

    thread_local Cache last;
    if (last.tag != id_ || last.pattern != pattern) {
      auto f = std::make_unique<icu::MessageFormat>(u(pattern), native(*this), e);
      check(e);
      last = {id_, std::move(pattern), std::move(f)};
    }
    std::vector<String> names;
    std::vector<icu::Formattable> values;
    for (auto& [key, v] : args) {
      names.push_back(u(key));
      std::visit(
        [&](auto& x) {
          using T = std::decay_t<decltype(x)>;
          if constexpr (std::is_same_v<T, std::string>) {
            values.emplace_back(u(x));
          } else if constexpr (std::is_same_v<T, Instant>) {
            values.emplace_back(double(x.time_since_epoch().count()), icu::Formattable::kIsDate);
          } else {
            values.emplace_back(x);
          }
        },
        v);
    }
    String out;
    last.formatter->format(names.data(), values.data(), names.size(), out, e);
    check(e);
    return utf(out);
  }

  std::string Locale::upper(std::string s) const {
    return utf(u(s).toUpper(native(*this)));
  }

  std::string Locale::lower(std::string s) const {
    return utf(u(s).toLower(native(*this)));
  }

  int Locale::compare(std::string a, std::string b) const {
    UErrorCode e{};
    auto f = own(icu::Collator::createInstance(native(*this), e), e);
    auto r = f->compare(u(a), u(b), e);
    check(e);
    return r;
  }

  std::string Locale::list(const std::vector<std::string>& items) const {
    UErrorCode e{};
    auto f = own(icu::ListFormatter::createInstance(native(*this), e), e);
    std::vector<String> values;
    for (auto& item : items) {
      values.push_back(u(item));
    }
    String out;
    f->format(values.data(), values.size(), out, e);
    check(e);
    return utf(out);
  }

  std::string transliterate(std::string text, std::string id) {
    UErrorCode e{};
    auto f = own(icu::Transliterator::createInstance(u(id), UTRANS_FORWARD, e), e);
    auto value = u(text);
    f->transliterate(value);
    return utf(value);
  }

  CharacterProperties properties(char32_t cp) {
    if (cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff)) {
      throw std::invalid_argument("Invalid Unicode scalar");
    }
    return {bool(u_isUAlphabetic(cp)),
      bool(u_isdigit(cp)),
      bool(u_isUWhiteSpace(cp)),
      bool(u_hasBinaryProperty(cp, UCHAR_EMOJI))};
  }

  std::string normalizeNfc(std::string s) {
    UErrorCode e{};
    auto f = icu::Normalizer2::getNFCInstance(e);
    check(e);
    auto result = f->normalize(u(s), e);
    check(e);
    return utf(result);
  }

  std::vector<std::string> Calendar::systems() {
    UErrorCode e{};
    auto items =
      own(icu::Calendar::getKeywordValuesForLocale("calendar", icu::Locale::getRoot(), false, e),
        e);
    std::vector<std::string> out;
    while (auto id = items->next(nullptr, e)) {
      if (auto key = uloc_toUnicodeLocaleType("calendar", id)) {
        out.emplace_back(key);
      }
    }
    check(e);
    return out;
  }

  Calendar::Calendar(Locale l)
    : locale_(std::move(l)) {
    UErrorCode e{};
    auto key = native(locale_).getUnicodeKeywordValue<std::string>("ca", e);
    if (!key.empty() && !std::ranges::contains(systems(), key)) {
      throw std::invalid_argument("Unknown calendar " + key);
    }
  }

  Calendar::Calendar(std::string id, Locale l)
    : Calendar(l.with("ca", id)) {
    if (id.empty()) {
      throw std::invalid_argument("Empty calendar");
    }
  }

  Calendar::Calendar(CalendarSystem s, Locale l)
    : Calendar(
        std::array{"gregory", "persian", "islamic", "hebrew", "chinese", "japanese", "iso8601"}.at(
          static_cast<size_t>(s)),
        l) {
  }

  DateInfo Calendar::inspect(Date d) const {
    auto c = civil(locale_, d);
    UErrorCode e{};
    DateInfo info{d,
      c->get(UCAL_ERA, e),
      c->get(UCAL_YEAR, e),
      c->get(UCAL_DAY_OF_WEEK, e),
      c->get(UCAL_WEEK_OF_YEAR, e),
      c->getActualMaximum(UCAL_DATE, e),
      c->getActualMaximum(UCAL_ORDINAL_MONTH, e) + 1,
      c->getActualMaximum(UCAL_DAY_OF_YEAR, e),
      bool(c->inTemporalLeapYear(e)),
      bool(c->get(UCAL_IS_LEAP_MONTH, e))};
    check(e);
    return info;
  }

  Date Calendar::add(Date d, Unit unit, int n) const {
    auto c = civil(locale_, d);
    UErrorCode e{};
    c->add(std::array{UCAL_DATE, UCAL_MONTH, UCAL_YEAR}.at(static_cast<size_t>(unit)), n, e);
    check(e);
    return read(*c);
  }

  Date Calendar::convert(Date d, const Calendar& source) const {
    return at(source.resolve(d, {}, "UTC"), "UTC");
  }

  Date Calendar::at(Instant t, std::string zone) const {
    auto c = calendar(locale_, zone);
    UErrorCode e{};
    c->setTime(t.time_since_epoch().count(), e);
    check(e);
    return read(*c);
  }

  Instant
  Calendar::resolve(Date d, std::chrono::milliseconds ms, std::string zone, bool later) const {
    if (ms.count() < 0 || ms >= std::chrono::days(1)) {
      throw std::invalid_argument("Invalid time");
    }
    return Instant(std::chrono::milliseconds(
      static_cast<int64_t>(timeOf(*civil(locale_, d, zone, ms.count(), later)))));
  }

  std::string Calendar::format(Date d, std::string pattern) const {
    return format(resolve(d, {}, "UTC"), "UTC", pattern);
  }

  std::string Calendar::format(Instant t, std::string zone, std::string pattern) const {
    UErrorCode e{};
    icu::SimpleDateFormat f(u(pattern), native(locale_), e);
    check(e);
    f.adoptCalendar(calendar(locale_, zone).release());
    String out;
    return utf(f.format(double(t.time_since_epoch().count()), out));
  }

  Date Calendar::parse(std::string text, std::string pattern) const {
    UErrorCode e{};
    icu::SimpleDateFormat f(u(pattern), native(locale_), e);
    check(e);
    auto c = calendar(locale_);
    c->clear();
    f.setLenient(false);
    icu::ParsePosition pos(0);
    auto input = u(text);
    f.parse(input, *c, pos);
    if (!pos.getIndex() || pos.getIndex() != input.length()) {
      throw std::invalid_argument("Invalid date");
    }
    return read(*c);
  }

  Preferences Locale::preferences() const {
    UErrorCode e{};
    auto l = native(*this);
    auto c = calendar(*this);
    auto digits = own(icu::NumberingSystem::createInstance(l, e), e);
    auto patterns = own(icu::DateTimePatternGenerator::createInstance(l, e), e);
    Preferences p;
    p.calendar = uloc_toUnicodeLocaleType("calendar", c->getType());
    p.numbering = digits->getName();
    p.hourCycle = std::array{"h11", "h12", "h23", "h24"}.at(patterns->getDefaultHourCycle(e));
    p.measurement = std::array{"metric", "ussystem", "uksystem"}.at(
      ulocdata_getMeasurementSystem(l.getName(), &e));
    p.firstDay = c->getFirstDayOfWeek(e);
    p.minimumDays = c->getMinimalDaysInFirstWeek();
    for (int i = 1; i <= 7; ++i) {
      auto day = static_cast<UCalendarDaysOfWeek>(i);
      auto type = c->getDayOfWeekType(day, e);
      if (type == UCAL_WEEKEND) {
        p.weekend[i - 1] = {0, 86400000};
      }
      if (type == UCAL_WEEKEND_ONSET) {
        p.weekend[i - 1] = {c->getWeekendTransition(day, e), 86400000};
      }
      if (type == UCAL_WEEKEND_CEASE) {
        p.weekend[i - 1] = {0, c->getWeekendTransition(day, e)};
      }
    }
    check(e);
    return p;
  }

  std::string Locale::measurement(double value, std::string unit) const {
    UErrorCode e{};
    auto measure = icu::MeasureUnit::forIdentifier(piece(unit), e);
    check(e);
    auto result = icu::number::NumberFormatter::withLocale(native(*this))
                    .unit(measure)
                    .formatDouble(value, e)
                    .toString(e);
    check(e);
    return utf(result);
  }

  std::string Locale::relative(double value, RelativeUnit unit) const {
    UErrorCode e{};
    icu::RelativeDateTimeFormatter f(native(*this), e);
    check(e);
    String out;
    f.formatNumeric(value,
      std::array{UDAT_REL_UNIT_SECOND,
        UDAT_REL_UNIT_MINUTE,
        UDAT_REL_UNIT_HOUR,
        UDAT_REL_UNIT_DAY,
        UDAT_REL_UNIT_WEEK,
        UDAT_REL_UNIT_MONTH,
        UDAT_REL_UNIT_YEAR}
        .at(static_cast<size_t>(unit)),
      out,
      e);
    check(e);
    return utf(out);
  }

  std::vector<std::string> Locale::segments(std::string text, Boundary kind) const {
    UErrorCode e{};
    auto factory = std::array{&icu::BreakIterator::createCharacterInstance,
      &icu::BreakIterator::createWordInstance,
      &icu::BreakIterator::createLineInstance,
      &icu::BreakIterator::createSentenceInstance}
                     .at(static_cast<size_t>(kind));
    auto iterator = own(factory(native(*this), e), e);
    auto input = u(text);
    iterator->setText(input);
    std::vector<std::string> result;
    int start = iterator->first();
    for (int end = iterator->next(); end != icu::BreakIterator::DONE; end = iterator->next()) {
      result.push_back(utf(input.tempSubStringBetween(start, end)));
      start = end;
    }
    return result;
  }

  double Locale::parseNumber(std::string text) const {
    UErrorCode e{};
    auto f = own(icu::NumberFormat::createInstance(native(*this), e), e);
    auto input = u(text);
    icu::ParsePosition pos(0);
    icu::Formattable value;
    f->parse(input, value, pos);
    if (!pos.getIndex() || pos.getIndex() != input.length()) {
      throw std::invalid_argument("Invalid number");
    }
    auto result = value.getDouble(e);
    check(e);
    return result;
  }

  std::string Locale::pattern(std::string skeleton) const {
    UErrorCode e{};
    auto f = own(icu::DateTimePatternGenerator::createInstance(native(*this), e), e);
    auto p = f->getBestPattern(u(skeleton), e);
    check(e);
    return utf(p);
  }

  std::string
  Calendar::range(Instant first, Instant last, std::string zone, std::string skeleton) const {
    if (first > last) {
      throw std::invalid_argument("Inverted interval");
    }
    UErrorCode e{};
    auto f = own(icu::DateIntervalFormat::createInstance(u(skeleton), native(locale_), e), e);
    f->setTimeZone(calendar(locale_, zone)->getTimeZone());
    icu::DateInterval interval(first.time_since_epoch().count(), last.time_since_epoch().count());
    String out;
    icu::FieldPosition position(0);
    f->format(&interval, out, position, e);
    check(e);
    return utf(out);
  }
}  // namespace ladybyte::i18n
