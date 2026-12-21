#include <catch2/catch_test_macros.hpp>

#include "ui/settings.lbxh"

TEST_CASE("LBX localized binding preserves button identity and focus") {
  using namespace ladybyte;
  using namespace ui::declarative;
  ui::Context context;
  auto translator = std::make_shared<l10n::Translator>(i18n::Locale("en-US"));
  auto language = std::make_shared<Localization>(translator);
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
  context.update();
  CHECK(button == ref.get());
  CHECK(ref.get()->text() == "تنظیمات");
  CHECK(ref.get()->isFocused());
  translator->remove("application", fa);
  context.update();
  CHECK(ref.get()->text() == "Settings");
  unmount(context);
}
