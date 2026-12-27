# Context

Owns a root element, text engine and [focus manager](FocusManager.md). Hover and capture targets are borrowed. A [WindowUiHost](../application/WindowUiHost.md) supplies one or you can drive it directly.

For reactive trees, see [declarative UI](Declarative.md).

For Web and UIKit, the platform owns rendering and input and supplies the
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

## Behavior and constraints

[MenuBar](MenuBar.md) shortcuts work across the tree. Open menus receive pointer hits above the underlying widgets.

Paint and dispatch run pending layout first. Resize in logical units. Use invalidatePaint to request another frame. Call `createElement<T>()` once for the root. A second call throws `std::logic_error` and preserves the tree. Use `setRoot` to replace it explicitly or `setRoot(nullptr)` to clear it. Either operation destroys the old tree and clears input targets. Recursive dispatch, removal and root replacement during input throw std::logic_error.

[API Reference · ui::Context](api:ui::Context)
