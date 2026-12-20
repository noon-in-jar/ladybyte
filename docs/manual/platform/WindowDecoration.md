# WindowDecoration

Controls native chrome on a live [Window](Window.md). At creation set `WindowDescriptor::decorated` true for Native or false for Frameless. Extended requires a runtime request. The SDL backend reads the borderless flag and, on macOS, the full-size content view.

## Example

```cpp
using namespace platform;
using Cap = WindowDecorationCapability;
// window is a live Window&.
auto choose = [&](Cap support, WindowDecoration mode) {
  return window.supports(support) && window.setDecoration(mode).has_value();
};
if (!choose(Cap::FramelessDecoration, WindowDecoration::Frameless)) return 1;
if (!window.setHitTestCallback([](Point p) {
  if (p.y < 6) return WindowHitTest::ResizeTop;
  return p.y < 36 ? WindowHitTest::Caption : WindowHitTest::Client;
})) return 1;
if (!window.setHitTestCallback({})) return 1;
if (!choose(Cap::NativeDecoration, WindowDecoration::Native)) return 1;
if (window.supports(Cap::ExtendedClientArea) &&
    !choose(Cap::ExtendedClientArea, WindowDecoration::Extended)) return 1;
auto actual = window.getDecoration();
```

## Behavior and constraints

| Mode | Content and input | Drivers |
| --- | --- | --- |
| Native | System frame and controls | Windows, Cocoa, X11, Wayland |
| Frameless | Client draws chrome and supplies drag regions | Same desktop drivers |
| Extended | Content extends under native title controls | Cocoa only |

Popups and other drivers including dummy expose no capabilities. Changing modes in fullscreen fails. Reapplying the current mode succeeds. Check each result even after a positive capability query. Unsupported requests return UnsupportedOperation. Observe WindowDecorationChangedEvent and WindowFrameInsetsChangedEvent through the window dispatcher.

## Dragging and resizing

The window owns one callback until replaced, cleared or destroyed. It can run outside polling. Keep captures valid and only classify the point. Return Client for controls, Caption for dragging or a Resize value for Top, Bottom, Left, Right or any corner. Exceptions and reserved button/menu values map to Client. Use these regions on Wayland. Windows also accepts explicit requests during pointer handling.

```cpp
if (window.supports(Cap::SystemMove)) {
  auto move = window.beginSystemMove();
}
if (window.supports(Cap::SystemResize)) {
  auto resize = window.beginSystemResize(ResizeEdge::BottomRight);
}
if (window.supports(Cap::SystemMenu)) {
  auto menu = window.showSystemMenu({12, 12}); // Windows or Wayland
}
```

See the [capability matrix](WindowDecorationCapability.md) and [TitleBarStyle](TitleBarStyle.md) for colors, bounds and native buttons.

[API Reference · platform::WindowDecoration](api:platform::WindowDecoration)
