#pragma once

#include <ladybyte/platform/window.h>

#include <SDL3/SDL_video.h>

#include <memory>

namespace ladybyte::platform::sdl3 {
  class Window final : public platform::Window {
    public:
      using Handle = std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)>;

      Window(Handle handle, std::optional<WindowId> parent);

      WindowId getId() const noexcept override;
      std::optional<WindowId> getParent() const noexcept override;
      core::Result<void, Error> show() override;
      core::Result<void, Error> hide() override;

      void requestClose() noexcept override {
        closeRequested_ = true;
      }

      void collectNativeClose(std::uint64_t timestamp) noexcept {
        requestClose();
        closeTimestamp_ = timestamp;
      }

      std::optional<std::uint64_t> closeTimestamp() const noexcept {
        return closeTimestamp_;
      }

      bool closeRequested() const noexcept {
        return closeRequested_;
      }

      core::Result<void, Error> startTextInput() override;
      core::Result<void, Error> stopTextInput() override;
      core::Result<void, Error> setTitle(std::string_view title) override;
      core::Result<void, Error> setSize(int width, int height) override;
      bool isVisible() const noexcept override;

      SDL_Window* nativeHandle() const noexcept {
        return handle_.get();
      }

    private:
      Handle handle_;
      std::optional<WindowId> parent_;
      bool closeRequested_ = false;
      std::optional<std::uint64_t> closeTimestamp_;
  };
}  // namespace ladybyte::platform::sdl3
