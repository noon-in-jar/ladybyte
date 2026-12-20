#include <ladybyte/application.h>
#include <ladybyte/ui/menu/menu_bar.h>

#include <SDL3/SDL.h>

#include <catch2/catch_test_macros.hpp>
using namespace ladybyte;

TEST_CASE("Host repaints on demand and routes window events") {
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
  application::Application app;
  auto created = app.createWindow();
  REQUIRE(created.has_value());
  auto& host = **created;
  auto button = std::make_unique<ui::Button>("Hello");
  auto* target = button.get();
  int clicks = 0;
  auto connection = target->clicked.subscribe<ui::Clicked>([&](auto&) {
    ++clicks;
    target->setText("سلام");
  });
  host.ui().setRoot(std::move(button));
  REQUIRE(host.renderIfNeeded().value());
  CHECK_FALSE(host.renderIfNeeded().value());
  auto id = static_cast<SDL_WindowID>(host.id().value);
  auto* window = SDL_GetWindowFromID(id);
  REQUIRE(SDL_SetWindowSize(window, 400, 250));
  SDL_Event event{};
  event.window.windowID = id;
  event.type = SDL_EVENT_WINDOW_RESIZED;
  REQUIRE(SDL_PushEvent(&event));
  event = {};
  event.button.windowID = id;
  event.button.button = SDL_BUTTON_LEFT;
  event.button.x = 20;
  event.button.y = 20;
  event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
  REQUIRE(SDL_PushEvent(&event));
  event.type = SDL_EVENT_MOUSE_BUTTON_UP;
  REQUIRE(SDL_PushEvent(&event));
  event = {};
  event.type = SDL_EVENT_QUIT;
  REQUIRE(SDL_PushEvent(&event));
  REQUIRE(app.run().has_value());
  CHECK(clicks == 1);
  CHECK(host.ui().needsLayout());
  CHECK(host.renderIfNeeded().value());
  CHECK(target->bounds().width == 400);
  CHECK_FALSE(host.renderIfNeeded().value());
}

TEST_CASE("Idle loop wakes for a scheduled callback and closes the last window") {
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
  application::Application app;
  auto created = app.createWindow();
  REQUIRE(created.has_value());
  bool fired = false;
  app.scheduleAfter(std::chrono::milliseconds(25), [&] {
    fired = true;
    SDL_Event event{};
    event.window.windowID = static_cast<SDL_WindowID>((*created)->id().value);
    event.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
    REQUIRE(SDL_PushEvent(&event));
  });
  REQUIRE(app.run().has_value());
  CHECK(fired);
}

TEST_CASE("Window host forwards menu modifiers without lock keys") {
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
  application::Application app;
  auto created = app.createWindow();
  REQUIRE(created.has_value());
  auto bar = std::make_unique<ui::MenuBar>();
  auto& item = bar->addMenu("File").addItem("Open");
  item.setShortcut(ui::Shortcut{'o', {.ctrl = true, .shift = true}});
  int count = 0;
  auto connection = item.invoked.subscribe<ui::MenuInvoked>([&](auto&) {
    ++count;
  });
  (*created)->ui().setRoot(std::move(bar));
  SDL_Event event{};
  event.type = SDL_EVENT_KEY_DOWN;
  event.key.windowID = static_cast<SDL_WindowID>((*created)->id().value);
  event.key.key = SDLK_O;
  event.key.mod = SDL_KMOD_RCTRL | SDL_KMOD_LSHIFT | SDL_KMOD_CAPS;
  REQUIRE(SDL_PushEvent(&event));
  event.type = SDL_EVENT_QUIT;
  REQUIRE(SDL_PushEvent(&event));
  REQUIRE(app.run().has_value());
  CHECK(count == 1);
}
