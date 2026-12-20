#pragma once

#include <ladybyte/core/result.h>
#include <ladybyte/graphics/canvas.h>
#include <ladybyte/graphics/export.h>
#include <ladybyte/platform/window.h>

#include <cstdint>
#include <string>

namespace ladybyte::graphics {

  struct Size {
      int width{}, height{};
  };

  struct Rect {
      int x{}, y{}, width{}, height{};
  };

  enum class ErrorCode {
    WindowNotFound,
    SurfaceUnavailable,
    InvalidRectangle,
    DrawFailed,
    PresentFailed
  };

  struct Error {
      ErrorCode code;
      std::string message;
  };

  // Non-owning view of a window's software surface. Use on the main thread.
  class LB_GRAPHICS_API Surface final {
    public:
      explicit Surface(const platform::Window& window) noexcept;

      [[nodiscard]] core::Result<Size, Error> getSize() const;
      [[nodiscard]] core::Result<void, Error> clear(Color color);
      [[nodiscard]] core::Result<void, Error> fillRect(Rect rect, Color color);
      [[nodiscard]] core::Result<void, Error> present();

    private:
      friend class CairoRenderer;
      core::Result<void, Error> upload(Size size, void* pixels, int pitch);
      platform::WindowId windowId_;
  };
}  // namespace ladybyte::graphics
