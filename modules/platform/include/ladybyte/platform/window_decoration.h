#pragma once

#include <ladybyte/core/geometry/rect.h>

#include <cstdint>
#include <functional>
#include <optional>

namespace ladybyte::platform {
  using Point = math::IVec2;
  using WindowBounds = core::Rect<int>;
  enum class WindowDecoration {
    Native,
    Extended,
    Frameless
  };
  enum class WindowButton {
    Close,
    Minimize,
    Maximize,
    Fullscreen
  };
  enum class WindowButtonState {
    Hidden,
    Disabled,
    Enabled
  };

  struct Color {
      std::uint8_t red{}, green{}, blue{};
      bool operator==(const Color&) const = default;
  };

  struct TitleBarStyle {
      std::optional<Color> backgroundColor, foregroundColor, borderColor;
      std::optional<float> height;
      bool showTitle = true;
      bool showIcon = true;
      bool transparent = false;
      bool operator==(const TitleBarStyle&) const = default;
  };
  enum class ResizeEdge {
    Top,
    Bottom,
    Left,
    Right,
    TopLeft,
    TopRight,
    BottomLeft,
    BottomRight
  };
  enum class WindowHitTest {
    Client,
    Caption,
    ResizeTop,
    ResizeBottom,
    ResizeLeft,
    ResizeRight,
    ResizeTopLeft,
    ResizeTopRight,
    ResizeBottomLeft,
    ResizeBottomRight,
    CloseButton,
    MinimizeButton,
    MaximizeButton,
    SystemMenu
  };
  using HitTestCallback = std::function<WindowHitTest(Point)>;
  enum class WindowDecorationCapability {
    NativeDecoration,
    FramelessDecoration,
    ExtendedClientArea,
    CustomTitleBarColor,
    CustomTitleBarHeight,
    TransparentTitleBar,
    NativeButtonVisibility,
    NativeButtonState,
    NativeButtonPosition,
    NativeButtonBounds,
    CustomHitTesting,
    SystemMove,
    SystemResize,
    SystemMenu,
    TitleVisibility,
    IconVisibility,
    NativeButtonHitTesting
  };
}  // namespace ladybyte::platform
