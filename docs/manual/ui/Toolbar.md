# Toolbar

Horizontal [Panel](Panel.md) with six units between children and a distinct toolbar theme. Add controls in display order.
Use a [MenuBar](MenuBar.md) for drop-down commands and keyboard shortcuts.

## Example

```cpp
ui::Panel root;
auto& bar = root.createElement<ui::Toolbar>();
bar.setPadding({10, 6, 10, 6});
bar.createElement<ui::Button>("File");
bar.createElement<ui::Label>("Ready");
```

## Behavior and constraints

Orientation and spacing are fixed by construction. Use a horizontal Panel for different spacing. See the [desktop recipe](../../cookbook/Desktop.md) for click wiring.

[API Reference · ui::Toolbar](api:ui::Toolbar)
