#include <catch2/catch_test_macros.hpp>
#include <ladybyte/text.h>

using namespace ladybyte::text;

TEST_CASE("Bundled typography validates UTF-8 and shapes Arabic and Latin",
		  "[text]") {
	REQUIRE(FontManager::add(LB_FONTS "Lato-Regular.ttf"));
	REQUIRE(FontManager::add(LB_FONTS "arabic/NotoNaskhArabic.ttf"));
	REQUIRE_FALSE(FontManager::add(LB_FONTS "missing.otf"));
	REQUIRE_FALSE(FontManager::families().empty());
	REQUIRE_FALSE(TextLayout("\xff"));
	TextStyle style{{"Lato", 20}};
	auto	  m = TextLayout("office", style).metrics();
	REQUIRE(m.width > 0);
	REQUIRE(m.glyphs < 6);
	REQUIRE(m.missing == 0);
	REQUIRE(Font{style.font}.metrics().ascent > 0);
	style.font.family = "Noto Naskh Arabic";
	auto arabic		  = TextLayout("سلام", style).metrics();
	REQUIRE(arabic.width > 0);
	REQUIRE(arabic.missing == 0);
	style.font.family = "DoesNotExist, Lato, Noto Naskh Arabic";
	style.wrap		  = true;
	auto mixed		  = TextLayout("hello سلام\nworld", style, 60);
	REQUIRE(mixed.metrics().lines >= 2);
	REQUIRE(mixed.metrics().missing == 0);
}
