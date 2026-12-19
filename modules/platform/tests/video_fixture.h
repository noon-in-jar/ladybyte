#pragma once

#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>

#include <catch2/catch_test_macros.hpp>

namespace ladybyte::platform {
  namespace test {
    struct VideoFixture {
        VideoFixture() {
          REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
        }

        ~VideoFixture() {
          SDL_Quit();
        }
    };
  }  // namespace test

}  // namespace ladybyte::platform
