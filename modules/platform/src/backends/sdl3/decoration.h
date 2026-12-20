#pragma once
#include "window.h"

namespace ladybyte::platform::sdl3 {
  inline auto unsupported() {
    return std::unexpected(Error{ErrorCode::UnsupportedOperation,
      "Window decoration operation unavailable for this window."});
  }

  inline auto failed(std::string message) {
    return std::unexpected(Error{ErrorCode::WindowOperationFailed, std::move(message)});
  }
#if defined(SDL_PLATFORM_MACOS)
  bool extended(SDL_Window*);
  void setExtended(SDL_Window*, bool);
  core::Result<void, Error> applyButton(SDL_Window*, WindowButton, WindowButtonState);
#elif defined(SDL_PLATFORM_WIN32)
  bool supportsColors(SDL_Window*);
#endif
#if defined(SDL_PLATFORM_MACOS) || defined(SDL_PLATFORM_WIN32)
  core::Result<void, Error> applyStyle(SDL_Window*, const TitleBarStyle&, const TitleBarStyle&);
#endif
}  // namespace ladybyte::platform::sdl3
