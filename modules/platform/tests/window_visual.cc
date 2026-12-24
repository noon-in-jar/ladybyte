#include <ladybyte/platform.h>

#include <SDL3/SDL.h>

#include <catch2/catch_test_macros.hpp>

namespace ladybyte::platform {
  namespace {
    struct DesktopFixture {
        ContextManager manager;

        DesktopFixture() {
          auto result = manager.initialize();
          if (!result) {
            FAIL(result.error().message);
          }
        }

        ~DesktopFixture() {
          manager.shutdown();
          SDL_Quit();
        }
    };

    void paint(SDL_Window* native, SDL_Color color) {
      auto* surface = SDL_GetWindowSurface(native);
      if (!surface
        || !SDL_FillSurfaceRect(surface,
          nullptr,
          SDL_MapSurfaceRGB(surface, color.r, color.g, color.b))
        || !SDL_UpdateWindowSurface(native)) {
        FAIL(SDL_GetError());
      }
    }

    // Reacquire the surface each frame because resizing invalidates it.
    void display(SDL_Window* native, SDL_Color color, Uint64 milliseconds) {
      const auto start = SDL_GetTicks();
      while (SDL_GetTicks() - start < milliseconds) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
          if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED
            || (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE)) {
            SKIP("Visual check cancelled.");
          }
        }
        if (native) {
          paint(native, color);
        }
        SDL_Delay(32);
      }
    }
  }  // namespace

  TEST_CASE_METHOD(DesktopFixture, "Open and reopen a modal child", "[visual][modal]") {
    auto& context = *manager.getContext();
    auto parent = context.createWindow(WindowDescriptor{});
    REQUIRE(parent.has_value());
    auto* owner = SDL_GetWindowFromID(static_cast<SDL_WindowID>(parent->value));
    REQUIRE(owner);
    SDL_PumpEvents();

    WindowDescriptor dialog;
    dialog.parent = *parent;
    dialog.modal = true;
    dialog.resizeable = false;
    dialog.width = 420;
    dialog.height = 400;
    for (bool visible : {true, false}) {
      dialog.visible = visible;
      auto child = context.createWindow(dialog);
      if (!child) {
        FAIL(child.error().message);
      }
      auto* native = SDL_GetWindowFromID(static_cast<SDL_WindowID>(child->value));
      REQUIRE(native);
      CHECK(SDL_GetWindowParent(native) == owner);
      CHECK((SDL_GetWindowFlags(native) & SDL_WINDOW_MODAL) != 0);
      CHECK(((SDL_GetWindowFlags(native) & SDL_WINDOW_HIDDEN) == 0) == visible);
      REQUIRE(context.destroyWindow(*child).has_value());
      REQUIRE(context.getWindow(*parent));
    }
  }

  TEST_CASE_METHOD(DesktopFixture, "Window changes from small blue to wide green", "[visual]") {
    auto& context = *manager.getContext();
    WindowDescriptor descriptor;
    descriptor.title = "Ladybyte | Blue | 480 x 320";
    descriptor.width = 480;
    descriptor.height = 320;
    auto id = context.createWindow(descriptor);
    if (!id) {
      FAIL(id.error().message);
    }
    auto* window = context.getWindow(*id);
    REQUIRE(window);
    auto* native = SDL_GetWindowFromID(static_cast<SDL_WindowID>(id->value));
    REQUIRE(native);
    display(native, {41, 101, 212, 255}, 2000);
    REQUIRE(window->setTitle("Ladybyte | Green | 760 x 360").has_value());
    REQUIRE(SDL_DestroyWindowSurface(native));
    REQUIRE(window->setSize(760, 360).has_value());
    REQUIRE(SDL_SyncWindow(native));
    INFO("SDL driver: " << SDL_GetCurrentVideoDriver());
    display(native, {24, 155, 94, 255}, 2000);
    int width, height;
    REQUIRE(SDL_GetWindowSize(native, &width, &height));
    CHECK(width == 760);
    CHECK(height == 360);
  }

  TEST_CASE_METHOD(DesktopFixture, "Borderless amber window disappears and returns", "[visual]") {
    auto& context = *manager.getContext();
    WindowDescriptor descriptor;
    descriptor.title = "Ladybyte | Visibility";
    descriptor.visible = false;
    descriptor.decorated = false;
    descriptor.resizeable = false;
    descriptor.width = 400;
    descriptor.height = 300;
    auto id = context.createWindow(descriptor);
    if (!id) {
      FAIL(id.error().message);
    }
    auto* window = context.getWindow(*id);
    REQUIRE(window);
    auto* native = SDL_GetWindowFromID(static_cast<SDL_WindowID>(id->value));
    REQUIRE(native);
    CHECK_FALSE(window->isVisible());
    REQUIRE(window->show().has_value());
    display(native, {240, 158, 36, 255}, 1500);
    CHECK(window->isVisible());
    REQUIRE(window->hide().has_value());
    display(nullptr, {}, 1000);
    CHECK_FALSE(window->isVisible());
    REQUIRE(window->show().has_value());
    display(native, {240, 158, 36, 255}, 1500);
    CHECK(window->isVisible());
  }

  TEST_CASE_METHOD(DesktopFixture, "Closing the parent closes its child", "[visual]") {
    auto& context = *manager.getContext();
    WindowDescriptor descriptor;
    descriptor.title = "Ladybyte | Close this parent";
    auto parent = context.createWindow(descriptor);
    REQUIRE(parent.has_value());
    descriptor.title = "Ladybyte | Child";
    descriptor.parent = *parent;
    descriptor.width = 360;
    descriptor.height = 200;
    auto child = context.createWindow(descriptor);
    REQUIRE(child.has_value());

    auto* parentHandle = SDL_GetWindowFromID(static_cast<SDL_WindowID>(parent->value));
    auto* childHandle = SDL_GetWindowFromID(static_cast<SDL_WindowID>(child->value));
    REQUIRE(parentHandle);
    REQUIRE(childHandle);
    paint(parentHandle, {41, 101, 212, 255});
    paint(childHandle, {240, 158, 36, 255});

    const auto start = SDL_GetTicks();
    while (SDL_GetTicks() - start < 4000) {
      context.processWindowCloseRequests();
      if (!context.getWindow(*parent)) {
        break;
      }
      if (!context.getWindow(*child) || SDL_HasEvent(SDL_EVENT_QUIT)
        || SDL_GetKeyboardState(nullptr)[SDL_SCANCODE_ESCAPE]) {
        SKIP("Visual check cancelled.");
      }
      SDL_Delay(16);
    }

    if (auto* window = context.getWindow(*parent)) {
      window->requestClose();
      context.processWindowCloseRequests();
    }
    CHECK_FALSE(context.getWindow(*parent));
    CHECK_FALSE(context.getWindow(*child));
    CHECK_FALSE(SDL_GetWindowFromID(static_cast<SDL_WindowID>(child->value)));
  }

  TEST_CASE_METHOD(DesktopFixture, "Desktop decoration transitions") {
    auto& context = *manager.getContext();
    auto id = context.createWindow({});
    REQUIRE(id);
    auto* window = context.getWindow(*id);
    REQUIRE(window);
    REQUIRE(window->getDecoration() == WindowDecoration::Native);
    int changes = 0;
    auto listener = context.getEventDispatcher().subscribe<WindowDecorationChangedEvent>(
      [&](const auto& event) {
        CHECK(event.windowId == *id);
        CHECK(event.decoration == WindowDecoration::Frameless);
        ++changes;
      });
    REQUIRE(window->setDecoration(WindowDecoration::Frameless));
    REQUIRE(window->setDecoration(WindowDecoration::Frameless));
    CHECK(window->getTitleBarHeight() == 0);
    REQUIRE(window->setHitTestCallback([](Point p) {
      return p.y < 24 ? WindowHitTest::Caption : WindowHitTest::Client;
    }));
    context.pollEvents();
    CHECK(changes == 1);
    listener.disconnect();
    REQUIRE(context.getWindow(*id));
    REQUIRE(window->setHitTestCallback({}));
    REQUIRE(window->setDecoration(WindowDecoration::Native));
    CHECK(window->getDecoration() == WindowDecoration::Native);
    if (window->supports(WindowDecorationCapability::ExtendedClientArea)) {
      REQUIRE(window->setDecoration(WindowDecoration::Extended));
      CHECK(window->getDecoration() == WindowDecoration::Extended);
      REQUIRE(window->setDecoration(WindowDecoration::Native));
    } else {
      CHECK_FALSE(window->setDecoration(WindowDecoration::Extended));
      CHECK(window->getDecoration() == WindowDecoration::Native);
    }
    if (window->supports(WindowDecorationCapability::NativeButtonVisibility)) {
      REQUIRE(window->setButtonState(WindowButton::Close, WindowButtonState::Hidden));
      CHECK(window->getButtonState(WindowButton::Close) == WindowButtonState::Hidden);
      REQUIRE(window->setButtonState(WindowButton::Close, WindowButtonState::Enabled));
    }
  }
}  // namespace ladybyte::platform
