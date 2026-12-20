# Context

Owns a root element, text engine and borrowed focus, hover and capture targets. A [WindowUiHost](../application/WindowUiHost.md) supplies one or you can drive it directly.

## Example

```cpp
ui::Context tree;
tree.resize({640, 480});
tree.setRoot(std::make_unique<ui::Button>("Open"));
if (tree.needsLayout()) tree.layout();
bool used = tree.dispatchEvent(ui::Input{ui::Action::Down, {4, 4}});
graphics::DisplayList list;
graphics::Canvas canvas(list);
if (tree.needsRedraw()) tree.paint(canvas);
```

## Behavior and constraints

[MenuBar](MenuBar.md) shortcuts work across the tree. Open menus receive pointer hits above the underlying widgets.

Paint and dispatch run pending layout first. Resize in logical units. Use invalidatePaint to request another frame. Replacing the root transfers ownership and clears input targets. Recursive dispatch, removal and root replacement during input throw std::logic_error.

[API Reference · ui::Context](api:ui::Context)
