#include "window.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_keyboard.h>

#include <expected>
#include <string>
#include <utility>

namespace ladybyte::platform::sdl3 {
  namespace {
    core::Result<void, Error> windowResult(bool success) {
      if (!success) {
        return std::unexpected(Error{ErrorCode::WindowOperationFailed, SDL_GetError()});
      }
      return {};
    }
  }  // namespace

  Window::Window(Handle handle, std::optional<WindowId> parent)
    : handle_(std::move(handle)),
      parent_(parent) {
    updateInsets();
  }

  WindowId Window::getId() const noexcept {
    return WindowId{SDL_GetWindowID(handle_.get())};
  }

  std::optional<WindowId> Window::getParent() const noexcept {
    return parent_;
  }

  core::Result<void, Error> Window::show() {
    return windowResult(SDL_ShowWindow(handle_.get()));
  }

  core::Result<void, Error> Window::hide() {
    return windowResult(SDL_HideWindow(handle_.get()));
  }

  core::Result<void, Error> Window::startTextInput() {
    return windowResult(SDL_StartTextInput(handle_.get()));
  }

  core::Result<void, Error> Window::stopTextInput() {
    return windowResult(SDL_StopTextInput(handle_.get()));
  }

  core::Result<void, Error> Window::setTitle(std::string_view title) {
    if (title.contains('\0')) {
      return std::unexpected(
        Error{ErrorCode::WindowOperationFailed, "Window title contains a null character."});
    }
    if (title == SDL_GetWindowTitle(nativeHandle())) {
      return {};
    }
    auto result = windowResult(SDL_SetWindowTitle(handle_.get(), std::string(title).c_str()));
    if (result) {
      enqueue(WindowTitleBarChangedEvent{});
    }
    return result;
  }

  core::Result<void, Error> Window::setSize(int width, int height) {
    if (width <= 0 || height <= 0) {
      return std::unexpected(
        Error{ErrorCode::WindowOperationFailed, "Window dimensions must be positive."});
    }
    return windowResult(SDL_SetWindowSize(handle_.get(), width, height));
  }

  bool Window::isVisible() const noexcept {
    return (SDL_GetWindowFlags(handle_.get()) & SDL_WINDOW_HIDDEN) == 0;
  }
}  // namespace ladybyte::platform::sdl3
