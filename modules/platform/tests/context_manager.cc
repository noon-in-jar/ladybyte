#include <ladybyte/platform.h>

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>

#include <catch2/catch_test_macros.hpp>
#include <utility>

namespace ladybyte::platform {
  namespace {
    struct VideoFixture {
        VideoFixture() {
          REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
        }

        ~VideoFixture() {
          SDL_Quit();
        }
    };
  }  // namespace

  TEST_CASE("An empty manager tolerates repeated shutdown") {
    ContextManager manager;
    manager.shutdown();
    manager.shutdown();

    CHECK_FALSE(manager.isInitialized());
    CHECK(manager.getContext() == nullptr);
    CHECK(std::as_const(manager).getContext() == nullptr);
  }

  TEST_CASE_METHOD(VideoFixture, "Default initialization acquires SDL video until destruction") {
    {
      ContextManager manager;
      REQUIRE(manager.initialize().has_value());
      CHECK(manager.isInitialized());
      REQUIRE(manager.getContext() != nullptr);
      CHECK(std::as_const(manager).getContext() == manager.getContext());
      CHECK(SDL_WasInit(SDL_INIT_VIDEO) == SDL_INIT_VIDEO);
    }
    CHECK(SDL_WasInit(SDL_INIT_VIDEO) == 0);
  }

  TEST_CASE_METHOD(VideoFixture, "Duplicate initialization preserves the active context") {
    ContextManager manager;
    REQUIRE(manager.initialize(Backend::SDL3).has_value());
    auto* original = manager.getContext();

    auto result = manager.initialize();
    REQUIRE_FALSE(result.has_value());
    CHECK(result.error().code == ErrorCode::AlreadyInitialized);
    CHECK_FALSE(result.error().message.empty());
    CHECK(manager.getContext() == original);
    CHECK(manager.isInitialized());
  }

  TEST_CASE_METHOD(VideoFixture, "Shutdown releases video and allows reinitialization") {
    ContextManager manager;
    REQUIRE(manager.initialize().has_value());
    manager.shutdown();

    CHECK_FALSE(manager.isInitialized());
    CHECK(manager.getContext() == nullptr);
    CHECK(SDL_WasInit(SDL_INIT_VIDEO) == 0);
    REQUIRE(manager.initialize(Backend::SDL3).has_value());
    CHECK(manager.getContext() != nullptr);
  }

  TEST_CASE_METHOD(VideoFixture, "Shutting down one manager preserves another video reference") {
    ContextManager first;
    ContextManager second;
    REQUIRE(first.initialize().has_value());
    REQUIRE(second.initialize().has_value());

    first.shutdown();
    first.shutdown();
    CHECK(second.isInitialized());
    CHECK(SDL_WasInit(SDL_INIT_VIDEO) == SDL_INIT_VIDEO);
    second.shutdown();
    CHECK(SDL_WasInit(SDL_INIT_VIDEO) == 0);
  }

  TEST_CASE_METHOD(VideoFixture, "An unsupported backend leaves the manager available for retry") {
    ContextManager manager;
    auto result = manager.initialize(static_cast<Backend>(-1));
    REQUIRE_FALSE(result.has_value());
    CHECK(result.error().code == ErrorCode::UnsupportedBackend);
    CHECK_FALSE(result.error().message.empty());
    CHECK_FALSE(manager.isInitialized());
    CHECK(manager.getContext() == nullptr);
    CHECK(manager.initialize().has_value());
  }

  TEST_CASE_METHOD(VideoFixture,
    "SDL initialization failure preserves the error and allows retry") {
    REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "invalid", SDL_HINT_OVERRIDE));
    ContextManager manager;
    auto result = manager.initialize();
    REQUIRE_FALSE(result.has_value());
    CHECK(result.error().code == ErrorCode::InitializationFailed);
    CHECK_FALSE(manager.isInitialized());
    CHECK(manager.getContext() == nullptr);
    CHECK(SDL_WasInit(SDL_INIT_VIDEO) == 0);

    const auto message = result.error().message;
    REQUIRE_FALSE(message.empty());
    SDL_ClearError();
    CHECK(result.error().message == message);

    REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
    CHECK(manager.initialize().has_value());
  }
}  // namespace ladybyte::platform
