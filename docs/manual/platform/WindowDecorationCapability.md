# WindowDecorationCapability

[Window](Window.md) checks the active SDL driver, window flags and native
facilities each time you call `supports`. Check again after switching
[decoration modes](WindowDecoration.md). Popups, dummy video and drivers
outside the desktop set below return false for every capability.

```cpp
using Cap = platform::WindowDecorationCapability;
if (window.supports(Cap::NativeButtonBounds)) {
  auto close = window.getButtonBounds(platform::WindowButton::Close);
  if (close) {
    // Reserve this rectangle when laying out the toolbar.
    auto occupied = *close;
  }
}
```

| Capability | When available |
| --- | --- |
| NativeDecoration, FramelessDecoration, CustomHitTesting | Windows, Cocoa, X11 and Wayland |
| ExtendedClientArea | Cocoa |
| TitleVisibility, TransparentTitleBar | Bordered Cocoa window |
| NativeButtonState, NativeButtonVisibility | Bordered Cocoa window |
| NativeButtonBounds | Bordered Cocoa or Windows window |
| CustomTitleBarColor | Bordered Windows window with DWM color support |
| SystemMove | Windows |
| SystemResize | Resizable Windows window |
| SystemMenu | Windows and Wayland |
| CustomTitleBarHeight, IconVisibility, NativeButtonPosition, NativeButtonHitTesting | No current driver |

A capability describes a group of operations. The close button can be absent
even if the driver supports reading button bounds. On Windows, reading button
state is separate from changing it. Check the result of each request.
See [TitleBarStyle](TitleBarStyle.md) for examples.

[API Reference](api:platform::WindowDecorationCapability)
