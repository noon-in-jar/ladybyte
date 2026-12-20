# TitleBarStyle

Configures the native title area independently of the [decoration mode](WindowDecoration.md). The window remembers the last accepted style. Unsupported fields reject the entire request.

## Example

```cpp
using namespace platform;
using Cap = WindowDecorationCapability;
TitleBarStyle style{};
if (window.supports(Cap::CustomTitleBarColor)) {
  style.backgroundColor = Color{28, 36, 54};
  style.foregroundColor = Color{255, 255, 255};
  style.borderColor = Color{70, 90, 120};
} else if (window.supports(Cap::TransparentTitleBar)) {
  style.transparent = true;
  style.showTitle = false;
}
auto applied = window.setTitleBarStyle(style);
auto current = window.getTitleBarStyle();
auto bounds = window.getTitleBarBounds();
auto height = window.getTitleBarHeight();
```

## Behavior and constraints

Windows supports DWM RGB colors when available. macOS supports title visibility and transparency. Linux can report the top inset including the border. Native bounds can have negative Y relative to the client origin. Frameless bounds are empty. Height and icon visibility overrides are unavailable.

## Native controls

```cpp
using namespace platform;
for (auto button : {WindowButton::Close, WindowButton::Minimize, WindowButton::Maximize}) {
  auto bounds = window.getButtonBounds(button);
  auto state = window.getButtonState(button);
  if (window.supports(WindowDecorationCapability::NativeButtonState)) {
    for (auto next : {WindowButtonState::Hidden, WindowButtonState::Disabled,
                      WindowButtonState::Enabled}) {
      if (!window.setButtonState(button, next)) break;
    }
  }
}
```

Windows reads state and bounds. macOS also changes state. The green button maps to Maximize. No independent Fullscreen control or positioning is exposed. Individual controls may be absent. Hiding controls leaves shortcuts and close handling intact.

[API Reference · platform::TitleBarStyle](api:platform::TitleBarStyle)
