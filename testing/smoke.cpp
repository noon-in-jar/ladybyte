#include <ladybyte.h>
#include <string_view>
#include <catch2/catch_test_macros.hpp>

TEST_CASE("LadyByte builds with C++23 language support") {
#ifdef _MSVC_LANG
    STATIC_REQUIRE(_MSVC_LANG > 202002L);
#else
    STATIC_REQUIRE(__cplusplus > 202002L);
#endif
}

TEST_CASE("Core exposes a build version through the umbrella header") {
    const char* version = ladybyte::core::version();
    REQUIRE(version != nullptr);
    REQUIRE_FALSE(std::string_view(version).empty());
}
