#include <ladybyte/graphics/surface.h>

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_surface.h>
#include <SDL3/SDL_video.h>

#include <expected>
#include <limits>

namespace ladybyte::graphics {
  namespace {
    // SDL owns the surface and invalidates it on resize. Never cache either pointer.
    struct Target {
        SDL_Window* window;
        SDL_Surface* surface;
    };

    core::Result<Target, Error> acquire(platform::WindowId id) {
      auto* window = SDL_GetWindowFromID(static_cast<SDL_WindowID>(id.value));
      if (!window) {
        return std::unexpected(Error{ErrorCode::WindowNotFound, SDL_GetError()});
      }

      auto* surface = SDL_GetWindowSurface(window);
      if (!surface) {
        return std::unexpected(Error{ErrorCode::SurfaceUnavailable, SDL_GetError()});
      }
      return Target{window, surface};
    }

    core::Result<void, Error> fill(platform::WindowId id, const SDL_Rect* rect, Color color) {
      auto target = acquire(id);
      if (!target) {
        return std::unexpected(target.error());
      }

      auto* surface = target->surface;
      const auto pixel =
        SDL_MapSurfaceRGBA(surface, color.red, color.green, color.blue, color.alpha);
      if (!SDL_FillSurfaceRect(surface, rect, pixel)) {
        return std::unexpected(Error{ErrorCode::DrawFailed, SDL_GetError()});
      }
      return {};
    }
  }  // namespace

  Surface::Surface(const platform::Window& window) noexcept
    : windowId_(window.getId()) {
  }

  core::Result<Size, Error> Surface::getSize() const {
    auto target = acquire(windowId_);
    if (!target) {
      return std::unexpected(target.error());
    }
    return Size{target->surface->w, target->surface->h};
  }

  core::Result<void, Error> Surface::clear(Color color) {
    return fill(windowId_, nullptr, color);
  }

  core::Result<void, Error> Surface::fillRect(Rect rect, Color color) {
    constexpr int limit = std::numeric_limits<int>::max();
    if (rect.width <= 0 || rect.height <= 0 || rect.x > limit - rect.width
      || rect.y > limit - rect.height) {
      return std::unexpected(Error{ErrorCode::InvalidRectangle,
        "Rectangle dimensions must be positive and edges must fit in an int."});
    }

    const SDL_Rect bounds{rect.x, rect.y, rect.width, rect.height};
    return fill(windowId_, &bounds, color);
  }

  core::Result<void, Error> Surface::present() {
    auto target = acquire(windowId_);
    if (!target) {
      return std::unexpected(target.error());
    }
    if (!SDL_UpdateWindowSurface(target->window)) {
      return std::unexpected(Error{ErrorCode::PresentFailed, SDL_GetError()});
    }
    return {};
  }

  core::Result<void, Error> Surface::upload(Size size, void* pixels, int pitch) {
    auto target = acquire(windowId_);
    if (!target) {
      return std::unexpected(target.error());
    }
    auto* surface = target->surface;
    if (size.width != surface->w || size.height != surface->h) {
      return std::unexpected(
        Error{ErrorCode::SurfaceUnavailable, "Surface resized during drawing"});
    }
    // Cairo RGB24 uses native-endian XRGB words. SDL handles destination pitch,
    // format conversion and locking. The wrapper borrows pixels only for the blit.
    auto* source =
      SDL_CreateSurfaceFrom(size.width, size.height, SDL_PIXELFORMAT_XRGB8888, pixels, pitch);
    if (!source) {
      return std::unexpected(Error{ErrorCode::DrawFailed, SDL_GetError()});
    }
    bool ok = SDL_BlitSurface(source, nullptr, surface, nullptr);
    SDL_DestroySurface(source);
    if (!ok) {
      return std::unexpected(Error{ErrorCode::DrawFailed, SDL_GetError()});
    }
    return {};
  }
}  // namespace ladybyte::graphics
