#include <ladybyte/platform.h>

#include "video_fixture.h"

namespace ladybyte::platform {
  using test::VideoFixture;

  TEST_CASE_METHOD(VideoFixture, "Preferences directory returns an owned path") {
    auto path = preferencesDirectory("Ladybyte", "platform-file-locations-test");
    REQUIRE(path);
    CHECK(path->is_absolute());
    CHECK((path->string().find("platform-file-locations-test/") != std::string::npos
      || path->string().ends_with("platform-file-locations-test")));
  }

  TEST_CASE("Preferences directory rejects invalid names") {
    CHECK_FALSE(preferencesDirectory("", "application"));
    CHECK_FALSE(preferencesDirectory("organization", ""));
    CHECK_FALSE(preferencesDirectory(std::string_view("org\0name", 7), "application"));
    CHECK_FALSE(preferencesDirectory("organization", std::string_view("app\0name", 8)));
  }
}  // namespace ladybyte::platform
