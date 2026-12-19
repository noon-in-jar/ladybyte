#include "context.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_init.h>

#include <expected>

namespace ladybyte::platform::sdl3 {
  core::Result<std::unique_ptr<Context>, Error> Context::create() {
    auto context = std::unique_ptr<Context>(new Context());

    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
      return std::unexpected(
        Error{.code = ErrorCode::InitializationFailed, .message = SDL_GetError()});
    }

    context->initialized_ = true;
    return context;
  }

  Context::~Context() {
    if (initialized_) {
      SDL_QuitSubSystem(SDL_INIT_VIDEO);
    }
  }
}  // namespace ladybyte::platform::sdl3
