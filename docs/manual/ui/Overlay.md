# Popups and modal windows

Context-owned manual Overlay and separate child-window APIs on this page remain SDL-specific. For shared retained overlays across SDL, Web, UIKit and AppKit, use [Portal](Portal.md), [Popup/Popover](Popup.md), and [Dialog](Dialog.md).

Choose a separate native child window or a panel drawn inside the current
window. Both use [OverlayKind](api:ui::OverlayKind). Use the main thread.

For multiple retained layers, use [Portal](Portal.md), [Popup](Popup.md),
[Dialog](Dialog.md) or [Tooltip and TooltipContent](Tooltip.md). These
share the same presentation order as the context-owned Overlay. The
context-owned form fixes its size from the supplied rectangle.

## In-window overlay

```cpp
ui::Context tree;
tree.resize({640, 480});
tree.createElement<ui::Panel>();
auto& dialog = tree.openOverlay(ui::OverlayKind::Modal, {120, 80, 320, 160});
dialog.setText("Save changes?");
dialog.setCss("padding: 16px; background: white");
auto& close = dialog.createElement<ui::Button>("Close");
auto dismiss = close.clicked.subscribe<ui::Clicked>(
  [&](const auto&) { tree.closeOverlay(); });
```

A [Context](Context.md) owns one [Overlay](api:ui::Overlay) above its root.
Use the host's `ui()` for an existing window. The rectangle uses logical
coordinates and positive dimensions. Layout fits it inside the viewport.
Opening a second overlay before closing the first throws `std::logic_error`.

Opening clears background capture and saves focus for restoration on dismissal. A modal traps [focus](FocusManager.md). A popup clears focus on opening and allows traversal across both trees. A popup dismisses on
outside press without activating the underlying control. A modal dims the
background, blocks its shortcuts and pointer input, and stays open on
outside press. Escape dismisses either kind after any open menu closes.
Call `closeOverlay()` from a listener to defer destruction until dispatch
finishes. Dismissal and root replacement invalidate borrowed overlay
references. Check `overlay()` for the current panel or null.

## Native window

```cpp
application::Application app;
auto window = app.createWindow();
if (!window) return 1;
auto child = app.createChildWindow(**window, ui::OverlayKind::Popup,
  {.width = 260, .height = 120});
if (!child) return 1;
auto& close = (*child)->createElement<ui::Button>("Dismiss");
auto dismiss = close.clicked.subscribe<ui::Clicked>(
  [host = *child](const auto&) { host->requestClose(); });
return app.run() ? 0 : 1;
```

Use `OverlayKind::Modal` for a native modal dialog. The parent must belong
to the same [Application](../application/Application.md). Each child has
its own host, root, events and styles. Popup windows request a borderless,
non-resizable native popup. The platform controls positioning and native
focus behavior. Handle creation errors on unsupported video drivers.
There is no automatic switch to in-window mode.

For application-owned hosts, `requestClose()` schedules closure in the
application loop. Closing a parent also destroys its native descendants.
Keep subscriptions alive and avoid using borrowed host pointers after
closure. For standalone hosts, use the platform window's close API.
