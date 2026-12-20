#include <ladybyte/graphics.h>
#include <ladybyte/platform.h>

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
