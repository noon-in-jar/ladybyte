#pragma once

#include <ladybyte/core/geometry.h>
#include <ladybyte/core/result.h>
#include <ladybyte/graphics/canvas.h>
#include <ladybyte/graphics/export.h>
#include <ladybyte/platform/window.h>

#include <cstdint>
#include <string>

namespace ladybyte::graphics {

  using Size = core::Size<int>;
  using Rect = core::Rect<int>;

  /// Software drawing failure category.
  enum class ErrorCode {
    WindowNotFound,
    SurfaceUnavailable,
    InvalidRectangle,
    DrawFailed,
    PresentFailed
  };

  /// Failure code and owned diagnostic.
  struct Error {
      ErrorCode code;
      std::string message;
  };

  /// Non-owning software surface. Each main-thread operation resolves the window ID anew.
  class LB_GRAPHICS_API Surface final {
    public:
      /// Remember the ID of a live window. Discard the view when it closes.
      explicit Surface(const platform::Window& window) noexcept;

      /// Return current pixel dimensions or a lookup error.
      [[nodiscard]] core::Result<Size, Error> getSize() const;
      /// Replace every pixel with color.
      [[nodiscard]] core::Result<void, Error> clear(Color color);
      /// @param rect Positive pixel extents with representable right and bottom edges.
      /// @param color Replacement pixel color.
      /// @return Drawing status after clipping to the surface.
      [[nodiscard]] core::Result<void, Error> fillRect(Rect rect, Color color);
      /// Update the visible window from the current software surface.
      [[nodiscard]] core::Result<void, Error> present();

    private:
      friend class CairoRenderer;
      core::Result<void, Error> upload(Size size, void* pixels, int pitch);
      platform::WindowId windowId_;
  };
}  // namespace ladybyte::graphics
