#include <ladybyte/l10n.h>

#include <iostream>

int main(int argc, char** argv) {
  using namespace ladybyte;
  i18n::Locale fa("fa-IR"), en("en-US");
  l10n::Translator t(en);
  if (argc > 1) {
    t.bind("application", fa, argv[1]);
  }
  std::cout << t.tr("Settings") << '\n';
  t.setLocale(fa);
  std::cout << t.tr("Settings") << '\n' << t.trc("action", "Save") << '\n';
  std::cout << fa.message(t.tr("{count, plural, one {# file} other {# files}}"),
    {{"count", int64_t(3)}})
            << '\n';
  i18n::Calendar greg("gregory", en);
  for (auto id : {"persian", "islamic-umalqura", "gregory"}) {
    i18n::Calendar c(id, fa);
    std::cout << c.format(c.convert({2024, 3, 20}, greg), "EEEE d MMMM y G") << '\n';
  }
}
