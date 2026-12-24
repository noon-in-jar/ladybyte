#include <ladybyte/graphics.h>
#include <ladybyte/platform.h>
#include <ladybyte/ui.h>

#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_surface.h>
#include <SDL3/SDL_video.h>

#include <catch2/catch_test_macros.hpp>
#include <limits>
#include <numbers>

namespace ladybyte::graphics {
  namespace {
    struct WindowFixture {
        platform::ContextManager manager;
        platform::WindowId id;

        WindowFixture() {
          REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
          REQUIRE(manager.initialize().has_value());
          platform::WindowDescriptor descriptor;
          descriptor.width = 64;
          descriptor.height = 48;
          descriptor.highPixelDensity = false;
          auto result = manager.getContext()->createWindow(descriptor);
          REQUIRE(result.has_value());
          id = *result;
        }

        ~WindowFixture() {
          manager.shutdown();
          SDL_Quit();
        }

        void checkPixel(int x, int y, Color expected) {
          auto* window = SDL_GetWindowFromID(static_cast<SDL_WindowID>(id.value));
          REQUIRE(window);
          auto* surface = SDL_GetWindowSurface(window);
          REQUIRE(surface);
          SDL_Color actual{};
          REQUIRE(SDL_ReadSurfacePixel(surface, x, y, &actual.r, &actual.g, &actual.b, &actual.a));
          CHECK(actual.r == expected.red);
          CHECK(actual.g == expected.green);
          CHECK(actual.b == expected.blue);
        }
    };
  }  // namespace

  TEST_CASE_METHOD(WindowFixture,
    "Surface clears and draws clipped rectangles in pixel coordinates") {
    Surface surface(*manager.getContext()->getWindow(id));
    auto size = surface.getSize();
    REQUIRE(size.has_value());
    CHECK(size->width == 64);
    CHECK(size->height == 48);

    const Color blue{10, 20, 200};
    const Color gold{240, 180, 30};
    REQUIRE(surface.clear(blue).has_value());
    REQUIRE(surface.fillRect({-2, 4, 10, 6}, gold).has_value());
    checkPixel(0, 4, gold);
    checkPixel(7, 9, gold);
    checkPixel(8, 9, blue);
    checkPixel(0, 10, blue);
    REQUIRE(surface.present().has_value());
  }

  TEST_CASE_METHOD(WindowFixture,
    "CSS borders render inside the box and outline outside",
    "[border]") {
    Surface surface(*manager.getContext()->getWindow(id));
    REQUIRE(surface.clear({255, 255, 255}).has_value());
    ui::Element box;
    box.setCss("background:black; border:4px solid red; border-left:6px solid blue;"
               "border-bottom-style:hidden; border-top-left-radius:16px; outline:2px solid green; "
               "outline-offset:2px");
    box.arrange({10, 10, 40, 28});
    DisplayList list;
    Canvas canvas(list);
    box.paint(canvas);
    REQUIRE(CairoRenderer{}.render(list, surface, 1).has_value());
    checkPixel(30, 11, {255, 0, 0});
    checkPixel(12, 24, {0, 0, 255});
    checkPixel(30, 36, {0, 0, 0});
    checkPixel(30, 7, {0, 128, 0});
    checkPixel(30, 9, {255, 255, 255});
    checkPixel(10, 10, {255, 255, 255});

    list.clear();
    REQUIRE(surface.clear({255, 255, 255}).has_value());
    box.setCss("border-top:4px dashed red; border-bottom:4px dotted blue");
    box.paint(canvas);
    REQUIRE(CairoRenderer{}.render(list, surface, 1).has_value());
    checkPixel(14, 11, {255, 0, 0});
    checkPixel(26, 11, {255, 255, 255});
    checkPixel(42, 36, {0, 0, 255});
    checkPixel(38, 36, {255, 255, 255});
  }

  TEST_CASE_METHOD(WindowFixture, "Surface reacquires pixels after resize") {
    auto* window = manager.getContext()->getWindow(id);
    Surface surface(*window);
    REQUIRE(surface.clear({0, 0, 0}).has_value());
    REQUIRE(window->setSize(96, 80).has_value());
    auto size = surface.getSize();
    REQUIRE(size.has_value());
    CHECK(size->width == 96);
    CHECK(size->height == 80);
    REQUIRE(surface.clear({10, 120, 80}).has_value());
    checkPixel(95, 79, {10, 120, 80});
    REQUIRE(surface.present().has_value());
  }

  TEST_CASE_METHOD(WindowFixture, "Invalid rectangle bounds leave the surface unchanged") {
    Surface surface(*manager.getContext()->getWindow(id));
    REQUIRE(surface.clear({6, 12, 24}).has_value());
    for (Rect rect :
      {Rect{0, 0, 0, 1}, Rect{0, 0, 2, -1}, Rect{1, 0, std::numeric_limits<int>::max(), 2}}) {
      auto result = surface.fillRect(rect, {255, 0, 0});
      REQUIRE_FALSE(result.has_value());
      CHECK(result.error().code == ErrorCode::InvalidRectangle);
    }
    checkPixel(0, 0, {6, 12, 24});
  }

  TEST_CASE_METHOD(WindowFixture, "Closing a window invalidates its surface") {
    auto& context = *manager.getContext();
    Surface surface(*context.getWindow(id));
    REQUIRE(surface.clear({}).has_value());
    REQUIRE(context.destroyWindow(id).has_value());
    auto size = surface.getSize();
    REQUIRE_FALSE(size.has_value());
    CHECK(size.error().code == ErrorCode::WindowNotFound);
    CHECK_FALSE(surface.clear({}).has_value());
    CHECK_FALSE(surface.fillRect({0, 0, 2, 2}, {}).has_value());
    CHECK_FALSE(surface.present().has_value());
  }
}  // namespace ladybyte::graphics

namespace ladybyte::graphics {
  TEST_CASE_METHOD(WindowFixture, "Cairo applies scale, rotation and translation in order") {
    Surface surface(*manager.getContext()->getWindow(id));
    DisplayList list;
    Canvas canvas(list);
    canvas.transform({{20, 10}, std::numbers::pi_v<float> / 2, {2, 3}});
    canvas.drawRect({0, 0, 5, 2}, {{255, 0, 0}});
    REQUIRE(CairoRenderer{}.render(list, surface, 1).has_value());
    checkPixel(15, 18, {255, 0, 0});
    checkPixel(12, 18, {255, 255, 255});
    checkPixel(15, 21, {255, 255, 255});
  }

  TEST_CASE_METHOD(WindowFixture, "Cairo replays retained text and scaled clipped shapes") {
    Surface surface(*manager.getContext()->getWindow(id));
    DisplayList list;
    Canvas c(list);
    c.save();
    c.translate({1, 1});
    c.clipRect({0, 0, 6, 6});
    c.drawRoundedRect({0, 0, 10, 10}, 2, {{255, 0, 0, 128}});
    c.restore();
    REQUIRE(list.commands().size() == 5);
    CHECK(std::holds_alternative<Save>(list.commands().front()));
    c.drawText(text::TextLayoutEngine{}.layout("سلام", {"Sans", 10}), {1, 9}, {0, 0, 0});
    REQUIRE(CairoRenderer{}.render(list, surface, 2).has_value());
    checkPixel(6, 6, {255, 127, 127});
    checkPixel(15, 6, {255, 255, 255});
    auto* pixels = SDL_GetWindowSurface(SDL_GetWindowFromID(static_cast<SDL_WindowID>(id.value)));
    bool ink = false;
    for (int y = 18; y < 48 && !ink; ++y) {
      for (int x = 0; x < 64; ++x) {
        SDL_Color color{};
        if (SDL_ReadSurfacePixel(pixels, x, y, &color.r, &color.g, &color.b, &color.a)
          && color.r < 200) {
          ink = true;
          break;
        }
      }
    }
    CHECK(ink);
    list.clear();
    CHECK(list.empty());
    c.restore();
    CHECK_FALSE(CairoRenderer{}.render(list, surface).has_value());
  }
}  // namespace ladybyte::graphics

namespace ladybyte::graphics {
  TEST_CASE_METHOD(WindowFixture, "Cairo plays retained paths and gradients in logical units") {
    Surface surface(*manager.getContext()->getWindow(id));
    DisplayList list;
    Canvas recorder(list);
    Paint brush{{0, 0, 0}};
    brush.gradient = LinearGradient{{0, 0}, {10, 0}, {{0, {255, 0, 0}}, {1, {0, 0, 255}}}};
    Path path;
    path.moveTo({0, 0});
    path.lineTo({15, 0});
    path.curveTo({15, 3}, {15, 6}, {15, 10});
    path.lineTo({0, 10});
    path.close();
    recorder.drawPath(path, brush);
    path.segments.clear();
    brush.gradient = RadialGradient{{22, 6}, 2, {{0, {}}, {1, {0, 255, 0}}}};
    recorder.drawCircle({22, 6}, 5, brush);
    Paint stroke{{0, 0, 0}, 2};
    stroke.dashes = {4, 4};
    recorder.drawLine({0, 16}, {30, 16}, stroke);
    REQUIRE(CairoRenderer{}.render(list, surface, 2).has_value());
    checkPixel(25, 8, {0, 0, 255});
    checkPixel(50, 12, {0, 255, 0});
    checkPixel(3, 32, {0, 0, 0});
    checkPixel(12, 32, {255, 255, 255});
  }
}  // namespace ladybyte::graphics

namespace ladybyte::graphics {
  TEST_CASE_METHOD(WindowFixture, "PNG decoding rejects missing and truncated inputs and plays a crop") {
    CHECK_FALSE(loadPng("missing-ladybyte-test-image.png"));
    // A two-pixel RGB scanline, red then green.
    constexpr unsigned char png[] = {
      137, 80, 78, 71, 13, 10, 26, 10, 0, 0, 0, 13, 73, 72, 68, 82,
      0, 0, 0, 2, 0, 0, 0, 1, 8, 2, 0, 0, 0, 123, 64, 232,
      221, 0, 0, 0, 15, 73, 68, 65, 84, 120, 156, 99, 248, 207, 192, 192,
      240, 159, 1, 0, 7, 255, 1, 255, 1, 127, 137, 167, 0, 0, 0, 0,
      73, 69, 78, 68, 174, 66, 96, 130,
    };
    auto bytes = std::as_bytes(std::span(png));
    CHECK_FALSE(decodePng(bytes.first(12)));
    CHECK_FALSE(decodePng(bytes, 0));
    auto image = decodePng(bytes, 2);
    REQUIRE(image);
    CHECK((*image)->density() == 2);
    Surface surface(*manager.getContext()->getWindow(id));
    DisplayList list;
    Canvas recorder(list);
    recorder.drawImage(*image, {1, 0, 1, 1}, {0, 0, 10, 10});
    REQUIRE(CairoRenderer{}.render(list, surface, 2).has_value());
    checkPixel(0, 0, {0, 255, 0});
    checkPixel(19, 19, {0, 255, 0});
    checkPixel(20, 20, {255, 255, 255});
  }
}  // namespace ladybyte::graphics
