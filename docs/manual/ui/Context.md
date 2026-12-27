# Context

Owns a root element, text engine and [focus manager](FocusManager.md). Hover and capture targets are borrowed. A [WindowUiHost](../application/WindowUiHost.md) supplies one or you can drive it directly.

For reactive trees, see [declarative UI](Declarative.md).

For Web, UIKit and AppKit, the platform owns rendering and input and supplies the
portable Context. The same `createElement`, `setRoot`, context-bound
declarative mount and `update` APIs manage one active root. Native drawing,
focus scopes and manual pointer routing below describe the SDL backend,
not the portable projection. See [iOS applications](../application/Projects.md)
for the UIKit subset.

## Example

```cpp
ui::Context tree;
tree.resize({640, 480});
auto& root = tree.createElement<ui::Panel>();
root.createElement<ui::Button>("Open");
if (tree.needsLayout()) tree.layout();
bool used = tree.dispatchEvent(ui::Input{ui::Action::Down, {4, 4}});
graphics::DisplayList list;
graphics::Canvas canvas(list);
if (tree.needsRedraw()) tree.paint(canvas);
```

Use [UI styles](Styles.md) for per-tree CSS and [overlays](Overlay.md) for popups and modal dialogs.

## Responsive viewport and safe areas

All six targets expose the same `Context::viewportMetrics()` snapshot in
logical UI units (not physical display pixels). The metrics describe the current
window or browser viewport, not the entire physical screen:

- `size`: full client extent; `safeArea`: left, top, right, bottom insets.
- `contentSize()`: space available to interactive UI, excluding these insets.
- `orientation()`: Unknown, Portrait, Landscape or Square, based on the actual
  viewport dimensions; `aspectRatio()`: full width/height (zero before sizing).
- `viewport()`: the safe content size, for compatibility with native layout.

The host applies safe-area layout automatically. Do not add these insets as
padding a second time. SDL lays out and clips the retained tree in safe-local
coordinates, translates native pointers, and paints the root's surface color
into the unsafe strips. Its popups and menus use the same safe bounds.
UIKit constrains the mounted root to its native safe-area layout guide. AppKit frames a scrolling document inside the window safe area without imposing content constraints on its resizable NSWindow.
Web reserves the browser's CSS `env(safe-area-inset-*)` space in its host
and measures the layout viewport (excluding scrollbars).

Android uses SDL's safe rectangle, including its API 30+ system-bar, display
cutout and gesture insets; the generated host extends SDLActivity to forward
legacy system-bar/cutout insets on API 28/29 and gesture insets on API 29.
Already-inset client areas should not be padded a second time. No changes to
the supported ABIs or minimum API are required. The keyboard is managed by
the platform's normal window resize/keyboard behavior, not a separate IME
inset API.

Imperative code can inspect the initial snapshot and subscribe to changes.
Keep the subscription alive; handle callbacks on the UI thread and defer
tree-ownership changes until dispatch finishes:

```cpp
auto& panel = context.createElement<ui::Panel>();
auto reflow = [&panel](const ui::ViewportMetrics& v) {
  panel.setOrientation(v.contentSize().width >= 600
    ? ui::Orientation::Horizontal : ui::Orientation::Vertical);
};
reflow(context.viewportMetrics());
auto viewportConnection = context.viewportEvents().subscribe<ui::ViewportChanged>(
  [reflow](const auto& event) { reflow(event.value); });
```

SDL contexts are independent per window. The portable backends currently
have a single host per instance. Updates are reactive in a declarative
component's render function, and unchanged snapshots do not notify. Apple
hosts coalesce layout notifications; Web updates after viewport resize.
Insets can change without a size change. Native CSS media queries and a
separate keyboard occlusion API are not implemented by this stage.

## Behavior and constraints

[MenuBar](MenuBar.md) shortcuts work across the tree. Open menus receive pointer hits above the underlying widgets.

Paint and dispatch run pending layout first. Resize in logical units. Use invalidatePaint to request another frame. Call `createElement<T>()` once for the root. A second call throws `std::logic_error` and preserves the tree. Use `setRoot` to replace it explicitly or `setRoot(nullptr)` to clear it. Either operation destroys the old tree and clears input targets. Recursive dispatch, removal and root replacement during input throw std::logic_error.

[API Reference · ui::Context](api:ui::Context)
