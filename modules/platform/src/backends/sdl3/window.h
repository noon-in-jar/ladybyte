#pragma once

#include <ladybyte/platform/events.h>
#include <ladybyte/platform/window.h>

#include <SDL3/SDL_video.h>

#include <array>
#include <memory>
#include <variant>
#include <vector>

namespace ladybyte::platform::sdl3 {
  class Context;

  class Window final : public platform::Window {
    public:
      using Handle = std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)>;

      Window(Handle handle, std::optional<WindowId> parent);

      WindowId getId() const noexcept override;
      std::optional<WindowId> getParent() const noexcept override;
      core::Result<void, Error> show() override;
      core::Result<void, Error> hide() override;

      bool supports(WindowDecorationCapability capability) const noexcept override;
      core::Result<void, Error> setDecoration(WindowDecoration decoration) override;
      core::Result<WindowDecoration, Error> getDecoration() const override;
      core::Result<void, Error> setButtonState(WindowButton button,
        WindowButtonState state) override;
      core::Result<WindowButtonState, Error> getButtonState(WindowButton button) const override;
      core::Result<WindowBounds, Error> getButtonBounds(WindowButton button) const override;
      core::Result<void, Error> setTitleBarStyle(const TitleBarStyle& style) override;
      core::Result<TitleBarStyle, Error> getTitleBarStyle() const override;
      core::Result<WindowBounds, Error> getTitleBarBounds() const override;
      core::Result<int, Error> getTitleBarHeight() const override;
      core::Result<void, Error> setHitTestCallback(HitTestCallback callback) override;
      core::Result<void, Error> beginSystemMove() override;
      core::Result<void, Error> beginSystemResize(ResizeEdge edge) override;
      core::Result<void, Error> showSystemMenu(Point position) override;

      void requestClose() noexcept override {
        closeRequested_ = true;
      }

      void collectNativeClose(std::uint64_t timestamp) noexcept {
        closeTimestamp_ = timestamp;
      }

      std::optional<std::uint64_t> closeTimestamp() const noexcept {
        return closeTimestamp_;
      }

      bool closeRequested() const noexcept {
        return closeRequested_ || closeTimestamp_.has_value();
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
      friend class Context;
      using Change = std::variant<WindowDecorationChangedEvent,
        WindowTitleBarChangedEvent,
        WindowButtonStateChangedEvent,
        WindowFrameInsetsChangedEvent>;
      void enqueue(Change change);
      std::vector<Change> changes_;
      std::optional<std::array<int, 4>> insets_;
      void updateInsets();
      HitTestCallback hitTest_;
      TitleBarStyle style_;
      // Destroy the SDL window before releasing callback storage.
      Handle handle_;
      std::optional<WindowId> parent_;
      bool closeRequested_ = false;
      std::optional<std::uint64_t> closeTimestamp_;
  };
}  // namespace ladybyte::platform::sdl3
