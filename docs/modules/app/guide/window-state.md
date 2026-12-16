# Reading window state

Call `app.window(id)` on the owner thread. The pointer is null before
creation dispatch or after destruction dispatch. Copy data needed beyond
the current frame and re-query after pumping, closing or shutdown.

| Fields | Initial observation on creation | Subsequent updates |
| --- | --- | --- |
| `width`, `height` | Requested client size | `WindowResized` |
| `pixelWidth`, `pixelHeight` | Initially the requested size | Framebuffer or surface resize |
| `x`, `y` | Zero | `WindowMoved` where available |
| `scale`, `scaleX`, `scaleY` | One | Scale event updates all three. Pixel resize derives per-axis ratios. |
| `focused`, `active` | False | Focus events update both. Property events can update active separately. |
| `foreground` | Current application foreground flag | Application foreground and background events |
| `surface`, `surfaceGeneration` | False and zero until a surface event | Availability events. Each false-to-true transition increments generation. |
| `minimized`, `maximized` | False | Minimize, maximize and restore events |
| `visible` | True except Android | Partial native property updates |
| `resizable`, `decorated` | Inferred true on Win32, Cocoa and X11 | Partial native property updates |
| `fullscreen`, `occluded`, `alwaysOnTop`, `transparent`, `modal` | False | Partial property payloads. Producer coverage varies by backend. |
| `displayId`, `safeArea` | Zero and zero edge insets | Optional property fields. A zero value can still represent the default. |
| `hovered` | False | Mouse enter and leave. Surface loss clears it. |
| `closeRequested` | False | True during close-request routing, then cleared if the state still exists. |

`is_visible()` combines visibility, foreground and minimization. A false
or zero property can simply mean no report has arrived. Read the
[API reference](../api/window-state.md) for each accessor and the [matrix](../../platform/compatibility.md)
for producer and command coverage.

Win32 and Cocoa explicitly observe decoration, resizing, fullscreen and
topmost state. X11 observes visibility, occlusion and selected window-manager
properties; the initial decoration and resize flags remain inferred. Wayland
observes fullscreen, activation and the current output ID. UIKit reports safe
area and display identity. An unset property in `WindowPropertiesChanged`
preserves the prior value. See [the command matrix](../../platform/compatibility.md) for
operations such as transparency that have narrower backend support.

## Read native and effective visibility

Call on the owner thread after dispatching window creation.

```cpp
if (const auto *state = app.window(id)) {
    std::cout << "Reported: " << state->visible
              << ", effective: " << state->is_visible() << '\n';
}
```
