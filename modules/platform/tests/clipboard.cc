#include <ladybyte/platform.h>

#include "video_fixture.h"

namespace ladybyte::platform {
  using test::VideoFixture;

  TEST_CASE_METHOD(VideoFixture, "Clipboard preserves UTF-8 and rejects truncated text") {
    ContextManager manager;
    REQUIRE(manager.initialize());
    const std::string text = "سلام\nLadybyte 🐞";
    REQUIRE(clipboard::writeText(text));
    CHECK_FALSE(clipboard::writeText(std::string("a\0b", 3)));
    CHECK(clipboard::readText().value() == text);
    REQUIRE(clipboard::writeText(""));
    CHECK_FALSE(clipboard::readText());
  }

  TEST_CASE_METHOD(VideoFixture, "Clipboard owns encoded images and custom binary data") {
    ContextManager manager;
    REQUIRE(manager.initialize());
    // A one-pixel PNG.
    const clipboard::Bytes png{
      137, 80, 78, 71, 13, 10, 26, 10, 0, 0, 0, 13, 73, 72, 68,
      82, 0, 0, 0, 1, 0, 0, 0, 1, 8, 4, 0, 0, 0, 181,
      28, 12, 2, 0, 0, 0, 11, 73, 68, 65, 84, 120, 218, 99, 100,
      248, 15, 0, 1, 5, 1, 1, 39, 24, 227, 102, 0, 0, 0, 0,
      73, 69, 78, 68, 174, 66, 96, 130
    };
    REQUIRE(clipboard::writeData("image/png", png));
    auto image = clipboard::readData("image/png");
    REQUIRE(image);
    const std::string type = "application/x-ladybyte";
    CHECK_FALSE(clipboard::readData(type));
    REQUIRE(clipboard::writeData(type, {0, 255, 0, 42}));
    CHECK(*image == png);
    CHECK_FALSE(clipboard::readData("image/png"));
    CHECK_FALSE(clipboard::writeData("", {1}));
    CHECK_FALSE(clipboard::writeData(type, {}));
    CHECK_FALSE(clipboard::readData(type + '\0'));
    CHECK(clipboard::readData(type).value() == clipboard::Bytes{0, 255, 0, 42});
    REQUIRE(clipboard::writeText("replace"));
    CHECK_FALSE(clipboard::readData(type));
  }
}  // namespace ladybyte::platform
