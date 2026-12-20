#pragma once

#include <ladybyte/core/geometry/rect.h>

#include <cstdint>
#include <functional>
#include <optional>

namespace ladybyte::platform {
  using Point = math::IVec2;
  using WindowBounds = core::Rect<int>;
  /// Requested native frame and client-area relationship.
  enum class WindowDecoration {
    /// Use the system frame.
    Native,
    /// Extend content into the title area on macOS.
    Extended,
    /// Remove the system frame.
    Frameless
  };
  /// Standard native control. Fullscreen has no independent backend control.
  enum class WindowButton {
    Close,
    Minimize,
    Maximize,
    Fullscreen
  };
  /// Requested visibility and enabled state of a native control.
  enum class WindowButtonState {
    Hidden,
    Disabled,
    Enabled
  };

  /// Opaque RGB bytes for native chrome.
  struct Color {
      std::uint8_t red{}, green{}, blue{};
      bool operator==(const Color&) const = default;
  };

  /// Native style request. Unsupported overrides reject the whole request.
  struct TitleBarStyle {
      std::optional<Color> backgroundColor, foregroundColor, borderColor;
      std::optional<float> height;
      bool showTitle = true;
      bool showIcon = true;
      bool transparent = false;
      bool operator==(const TitleBarStyle&) const = default;
  };
  /// Edge or corner for a system resize gesture.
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
  /// Pointer classification. Reserved controls fall back to client input.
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
  /// Synchronous classification in window units. Avoid mutation and exceptions.
  using HitTestCallback = std::function<WindowHitTest(Point)>;
  /// Runtime operation family. Individual requests can still fail.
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
