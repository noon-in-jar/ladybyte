# Window

Borrow a window by ID from its context. It owns a dispatcher and exposes native operations through results. Here window is a reference.

## Example

```cpp
auto id = window.getId();
auto parent = window.getParent();
if (!window.hide() || !window.setTitle("Editor")) return 1;
if (!window.setSize(960, 540) || !window.show()) return 1;
if (window.isVisible() && window.startTextInput()) {
  // Poll for text events while the window remains alive.
  if (!window.stopTextInput()) return 1;
}
window.requestClose();
```

## Behavior and constraints

Visibility checks the hidden flag, not occlusion. A compositor can override sizing. Closing is deferred and does not synthesize a native event. Reacquire by ID after polling. Use [PlatformEvent](PlatformEvent.md) for input and [WindowDecoration](WindowDecoration.md) for chrome.

[API Reference · platform::Window](api:platform::Window)
