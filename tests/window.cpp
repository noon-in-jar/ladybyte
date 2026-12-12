#include <catch2/catch_test_macros.hpp>
#include <ladybyte.h>
#include <type_traits>

using namespace ladybyte::app;

TEST_CASE("A closed window owns no backend") {
	STATIC_REQUIRE_FALSE(std::is_copy_constructible_v<Window>);
	Window window;
	window.close();
	window.close();
	REQUIRE_FALSE(window.poll());
	REQUIRE(window.backend() == WindowBackend::Automatic);
}

TEST_CASE("Invalid window settings fail before accessing a display") {
	Window window;
	REQUIRE_FALSE(window.open({.width = 0}));
	REQUIRE_FALSE(window.open({.height = -1}));
	REQUIRE_FALSE(window.open({.width = 32768}));
	REQUIRE_FALSE(window.open({.width = 30000, .height = 30000}));
	REQUIRE_FALSE(window.open({.title = std::string("a\0b", 3)}));
	REQUIRE_FALSE(window.open({.backend = WindowBackend::Android}));
	REQUIRE_FALSE(window.open({.backend = WindowBackend::UIKit}));
	REQUIRE_FALSE(window.poll());
}
