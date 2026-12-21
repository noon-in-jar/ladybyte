#include <ladybyte/platform.h>

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_video.h>

#include <catch2/catch_test_macros.hpp>
#include <string_view>
#include <utility>

#include "video_fixture.h"

namespace ladybyte::platform {
  using test::VideoFixture;

  TEST_CASE_METHOD(VideoFixture, "A context creates and updates a native window") {
    ContextManager manager;
    REQUIRE(manager.initialize().has_value());
    auto& context = *manager.getContext();
    WindowDescriptor descriptor;
    descriptor.visible = false;
    descriptor.decorated = false;
    descriptor.resizeable = false;
    descriptor.role = WindowRole::Utility;
    auto id = context.createWindow(descriptor);
    REQUIRE(id.has_value());
    auto* window = context.getWindow(*id);
    REQUIRE(window);
    CHECK(window->getId() == *id);
    CHECK_FALSE(window->getParent());
    CHECK(std::as_const(context).getWindow(*id) == window);
    CHECK_FALSE(window->isVisible());
    auto* native = SDL_GetWindowFromID(static_cast<SDL_WindowID>(id->value));
    REQUIRE(native);
    CHECK(SDL_GetWindowTitle(native) == descriptor.title);
    CHECK((SDL_GetWindowFlags(native) & SDL_WINDOW_BORDERLESS) != 0);
    CHECK((SDL_GetWindowFlags(native) & SDL_WINDOW_RESIZABLE) == 0);
    CHECK((SDL_GetWindowFlags(native) & SDL_WINDOW_UTILITY) != 0);
    REQUIRE(window->show().has_value());
    CHECK(window->isVisible());
    REQUIRE(window->hide().has_value());
    CHECK_FALSE(window->isVisible());
    REQUIRE(window->setTitle(std::string_view("Hello world", 5)).has_value());
    CHECK(std::string_view(SDL_GetWindowTitle(native)) == "Hello");
    REQUIRE(window->setSize(320, 240).has_value());
    CHECK_FALSE(window->setSize(0, 100).has_value());
    int width, height;
    REQUIRE(SDL_GetWindowSize(native, &width, &height));
    CHECK(width == 320);
    CHECK(height == 240);
    REQUIRE(context.destroyWindow(*id).has_value());
    CHECK(context.getWindow(*id) == nullptr);
    CHECK(std::as_const(context).getWindow(*id) == nullptr);
    auto again = context.destroyWindow(*id);
    REQUIRE_FALSE(again.has_value());
    CHECK(again.error().code == ErrorCode::WindowNotFound);
  }

  TEST_CASE_METHOD(VideoFixture, "Invalid window requests leave the context usable") {
    ContextManager manager;
    REQUIRE(manager.initialize().has_value());
    auto& context = *manager.getContext();
    WindowDescriptor descriptor;
    SECTION("embedded null in title") {
      descriptor.title = std::string("a\0b", 3);
    }
    SECTION("zero width") {
      descriptor.width = 0;
    }
    SECTION("unknown role") {
      descriptor.role = static_cast<WindowRole>(-1);
    }
    SECTION("invalid dimensions") {
      descriptor.height = -1;
    }
    SECTION("popup without parent") {
      descriptor.role = WindowRole::Popup;
    }
    SECTION("modal without parent") {
      descriptor.modal = true;
    }
    SECTION("missing parent") {
      descriptor.parent = WindowId{};
    }
    auto result = context.createWindow(descriptor);
    REQUIRE_FALSE(result.has_value());
    CHECK(result.error().code
      == (descriptor.parent ? ErrorCode::WindowNotFound : ErrorCode::InvalidWindowDescriptor));
    CHECK(context.createWindow({}).has_value());
  }

  TEST_CASE_METHOD(VideoFixture, "Destroying a parent removes only its descendants and itself") {
    ContextManager manager;
    REQUIRE(manager.initialize().has_value());
    auto& context = *manager.getContext();
    auto root = context.createWindow({});
    auto sibling = context.createWindow({});
    REQUIRE(root.has_value());
    REQUIRE(sibling.has_value());
    WindowDescriptor descriptor;
    descriptor.parent = *root;
    descriptor.modal = true;
    auto child = context.createWindow(descriptor);
    REQUIRE(child.has_value());
    REQUIRE(context.getWindow(*child));
    CHECK(context.getWindow(*child)->getParent() == *root);
    descriptor.parent = *child;
    descriptor.modal = false;
    auto grandchild = context.createWindow(descriptor);
    REQUIRE(grandchild.has_value());
    REQUIRE(context.destroyWindow(*root).has_value());
    CHECK_FALSE(context.getWindow(*child));
    CHECK_FALSE(context.getWindow(*grandchild));
    CHECK(context.getWindow(*sibling));
  }

  TEST_CASE_METHOD(VideoFixture,
    "Contexts isolate window IDs and release native windows on shutdown") {
    ContextManager owner;
    ContextManager other;
    REQUIRE(owner.initialize().has_value());
    REQUIRE(other.initialize().has_value());
    auto id = owner.getContext()->createWindow({});
    REQUIRE(id.has_value());
    CHECK_FALSE(other.getContext()->getWindow(*id));
    CHECK_FALSE(other.getContext()->destroyWindow(*id).has_value());
    const auto nativeId = static_cast<SDL_WindowID>(id->value);
    REQUIRE(SDL_GetWindowFromID(nativeId));
    owner.shutdown();
    CHECK_FALSE(SDL_GetWindowFromID(nativeId));
  }

  TEST_CASE_METHOD(VideoFixture, "Invalid window updates preserve the previous title and size") {
    ContextManager manager;
    REQUIRE(manager.initialize().has_value());
    auto& context = *manager.getContext();
    WindowDescriptor descriptor;
    descriptor.title = "Original";
    descriptor.width = 480;
    descriptor.height = 270;
    auto id = context.createWindow(descriptor);
    REQUIRE(id.has_value());
    auto* window = context.getWindow(*id);
    REQUIRE(window);
    auto* native = SDL_GetWindowFromID(static_cast<SDL_WindowID>(id->value));
    REQUIRE(native);

    auto title = window->setTitle(std::string_view("a\0b", 3));
    REQUIRE_FALSE(title.has_value());
    CHECK(title.error().code == ErrorCode::WindowOperationFailed);
    CHECK(SDL_GetWindowTitle(native) == descriptor.title);
    for (auto [width, height] : {std::pair{0, 1}, {-1, 1}, {1, 0}, {1, -1}}) {
      auto size = window->setSize(width, height);
      REQUIRE_FALSE(size.has_value());
      CHECK(size.error().code == ErrorCode::WindowOperationFailed);
    }
    int width, height;
    REQUIRE(SDL_GetWindowSize(native, &width, &height));
    CHECK(width == descriptor.width);
    CHECK(height == descriptor.height);
    REQUIRE(window->setTitle("").has_value());
    CHECK(std::string_view(SDL_GetWindowTitle(native)).empty());
  }

  TEST_CASE_METHOD(VideoFixture, "Windows keep independent visibility and lifetime") {
    ContextManager manager;
    REQUIRE(manager.initialize().has_value());
    auto& context = *manager.getContext();
    auto first = context.createWindow({});
    REQUIRE(first.has_value());
    auto* window = context.getWindow(*first);
    REQUIRE(window);
    CHECK(window->isVisible());
    auto second = context.createWindow({});
    REQUIRE(second.has_value());
    REQUIRE(*first != *second);
    REQUIRE(context.getWindow(*second));
    for (int i = 0; i < 2; ++i) {
      REQUIRE(window->hide().has_value());
      CHECK_FALSE(window->isVisible());
      CHECK(context.getWindow(*second)->isVisible());
    }
    REQUIRE(context.destroyWindow(*second).has_value());
    CHECK(context.getWindow(*first) == window);
    REQUIRE(window->show().has_value());
    REQUIRE(window->show().has_value());
    CHECK(window->isVisible());
  }

  TEST_CASE_METHOD(VideoFixture,
    "Destroying a child keeps the parent and rejects stale parent IDs") {
    ContextManager manager;
    REQUIRE(manager.initialize().has_value());
    auto& context = *manager.getContext();
    auto parent = context.createWindow({});
    REQUIRE(parent.has_value());
    WindowDescriptor descriptor;
    descriptor.parent = *parent;
    auto child = context.createWindow(descriptor);
    REQUIRE(child.has_value());
    REQUIRE(context.destroyWindow(*child).has_value());
    CHECK(context.getWindow(*parent));
    descriptor.parent = *child;
    auto result = context.createWindow(descriptor);
    REQUIRE_FALSE(result.has_value());
    CHECK(result.error().code == ErrorCode::WindowNotFound);
  }

  namespace {
    void pushClose(WindowId id) {
      SDL_Event event{};
      event.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
      event.window.windowID = static_cast<SDL_WindowID>(id.value);
      REQUIRE(SDL_PushEvent(&event));
    }
  }  // namespace

  TEST_CASE_METHOD(VideoFixture, "Cancelling a native close only vetoes that request") {
    ContextManager manager;
    REQUIRE(manager.initialize());
    auto& context = *manager.getContext();
    auto id = context.createWindow({});
    REQUIRE(id);
    auto guard =
      context.getEventDispatcher().subscribe<WindowCloseRequestedEvent>([](const auto& event) {
        event.cancel();
      });
    pushClose(*id);
    context.processWindowCloseRequests();
    REQUIRE(context.getWindow(*id));
    guard.disconnect();
    pushClose(*id);
    context.pollEvents();
    CHECK_FALSE(context.getWindow(*id));
  }

  TEST_CASE_METHOD(VideoFixture, "Closing a parent releases all descendants exactly once") {
    ContextManager manager;
    REQUIRE(manager.initialize().has_value());
    auto& context = *manager.getContext();
    auto parent = context.createWindow({});
    auto independent = context.createWindow({});
    REQUIRE(parent.has_value());
    REQUIRE(independent.has_value());
    WindowDescriptor descriptor;
    descriptor.parent = *parent;
    auto first = context.createWindow(descriptor);
    auto second = context.createWindow(descriptor);
    REQUIRE(first.has_value());
    REQUIRE(second.has_value());
    descriptor.parent = *first;
    auto nested = context.createWindow(descriptor);
    REQUIRE(nested.has_value());

    SECTION("native close button") {
      pushClose(*parent);
    }
    SECTION("application request") {
      REQUIRE(context.getWindow(*parent));
      context.getWindow(*parent)->requestClose();
      CHECK(context.getWindow(*parent));
    }
    SECTION("overlapping and repeated requests") {
      pushClose(*first);
      pushClose(*parent);
      pushClose(*parent);
    }

    context.processWindowCloseRequests();
    context.processWindowCloseRequests();
    for (auto id : {*parent, *first, *second, *nested}) {
      CHECK_FALSE(context.getWindow(id));
      CHECK_FALSE(SDL_GetWindowFromID(static_cast<SDL_WindowID>(id.value)));
    }
    CHECK(context.getWindow(*independent));
    CHECK_FALSE(SDL_HasEvent(SDL_EVENT_WINDOW_CLOSE_REQUESTED));
  }

  TEST_CASE_METHOD(VideoFixture,
    "Child close requests preserve parent, sibling and unrelated events") {
    ContextManager manager;
    ContextManager other;
    REQUIRE(manager.initialize().has_value());
    REQUIRE(other.initialize().has_value());
    auto& context = *manager.getContext();
    auto parent = context.createWindow({});
    REQUIRE(parent.has_value());
    WindowDescriptor descriptor;
    descriptor.parent = *parent;
    auto child = context.createWindow(descriptor);
    auto sibling = context.createWindow(descriptor);
    REQUIRE(child.has_value());
    REQUIRE(sibling.has_value());

    SDL_Event event{};
    event.type = SDL_EVENT_USER;
    REQUIRE(SDL_PushEvent(&event));
    pushClose(*child);
    other.getContext()->processWindowCloseRequests();
    CHECK(SDL_HasEvent(SDL_EVENT_WINDOW_CLOSE_REQUESTED));
    context.processWindowCloseRequests();
    CHECK_FALSE(context.getWindow(*child));
    CHECK(context.getWindow(*parent));
    CHECK(context.getWindow(*sibling));
    CHECK(SDL_HasEvent(SDL_EVENT_USER));
  }

  TEST_CASE_METHOD(VideoFixture, "Unavailable decorations return errors without changing the window") {
    ContextManager manager;
    REQUIRE(manager.initialize());
    auto& context = *manager.getContext();
    auto id = context.createWindow({});
    REQUIRE(id);
    auto* window = context.getWindow(*id);
    REQUIRE(window);
    CHECK_FALSE(window->supports(WindowDecorationCapability::NativeDecoration));
    auto unavailable = [](auto result) {
      REQUIRE_FALSE(result);
      CHECK(result.error().code == ErrorCode::UnsupportedOperation);
    };
    unavailable(window->getDecoration());
    unavailable(window->setDecoration(WindowDecoration::Frameless));
    unavailable(window->setButtonState(WindowButton::Close, WindowButtonState::Hidden));
    unavailable(window->getButtonBounds(WindowButton::Close));
    unavailable(window->getButtonState(WindowButton::Close));
    unavailable(window->getTitleBarStyle());
    unavailable(window->setTitleBarStyle({}));
    unavailable(window->getTitleBarBounds());
    unavailable(window->getTitleBarHeight());
    unavailable(window->beginSystemMove());
    unavailable(window->beginSystemResize(ResizeEdge::TopLeft));
    unavailable(window->showSystemMenu({0, 0}));
    unavailable(window->setHitTestCallback([](Point) { return WindowHitTest::Caption; }));
    int changes = 0;
    auto listener = window->getEventDispatcher().subscribe<WindowDecorationChangedEvent>(
      [&](const auto&) { ++changes; });
    context.pollEvents();
    CHECK(changes == 0);
    CHECK(context.getWindow(*id) == window);
  }

  TEST_CASE_METHOD(VideoFixture, "Window theme and title changes are routed during polling") {
    ContextManager manager;
    REQUIRE(manager.initialize());
    auto& context = *manager.getContext();
    auto id = context.createWindow({});
    REQUIRE(id);
    auto* window = context.getWindow(*id);
    int titles = 0, themes = 0;
    auto title = window->getEventDispatcher().subscribe<WindowTitleBarChangedEvent>(
      [&](const auto& event) {
        CHECK(event.windowId == *id);
        ++titles;
      });
    auto theme = context.getEventDispatcher().subscribe<WindowThemeChangedEvent>(
      [&](const auto& event) {
        CHECK(event.windowId == *id);
        ++themes;
      });
    REQUIRE(window->setTitle("New title"));
    REQUIRE(window->setTitle("New title"));
    CHECK(titles == 0);
    SDL_Event event{};
    event.type = SDL_EVENT_SYSTEM_THEME_CHANGED;
    REQUIRE(SDL_PushEvent(&event));
    context.pollEvents();
    context.pollEvents();
    CHECK(titles == 1);
    CHECK(themes == 1);
  }
}  // namespace ladybyte::platform
