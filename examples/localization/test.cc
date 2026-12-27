#include <catch2/catch_test_macros.hpp>

#include "ui/settings.lbxh"

TEST_CASE("LBX localized binding preserves button identity and focus") {
  using namespace ladybyte;
  using namespace ui::declarative;
  ui::Context context;
  auto translator = std::make_shared<l10n::Translator>(i18n::Locale("en-US"));
  auto language = std::make_shared<Localization>(translator);
  auto direction = bindDirection(context, *translator);
  CHECK(context.direction() == ui::Direction::LeftToRight);
  ElementRef<ui::Button> ref;
  mount<sample::Settings>(context, language, ref);
  auto button = ref.get();
  REQUIRE(button);
  CHECK(button->text() == "Settings");
  REQUIRE(button->requestFocus());
  i18n::Locale fa("fa-IR");
  translator->install("application", fa, [](auto&) {
    return "تنظیمات";
  });
  translator->setLocale(fa);
  CHECK(context.direction() == ui::Direction::RightToLeft);
  context.update();
  CHECK(button == ref.get());
  CHECK(ref.get()->text() == "تنظیمات");
  CHECK(ref.get()->isFocused());
  auto preferences = translator->preferences();
  preferences.rightToLeft = false;
  translator->configure(preferences);
  CHECK(context.direction() == ui::Direction::LeftToRight);
  translator->remove("application", fa);
  context.update();
  CHECK(ref.get()->text() == "Settings");
  unmount(context);
}
