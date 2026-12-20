# Insets

Four independent edge distances in left, top, right, bottom order.

## Example

```cpp
core::Insets<int> zero{};
core::Insets<float> padding{8, 4, 8, 4};
ui::Panel panel;
panel.setPadding(padding);
```

## Behavior and constraints

Include `<ladybyte/ui.h>` for Panel. Padding reduces available content space. [Box](../ui/Box.md) margins instead occupy space outside bounds.

[API Reference · core::Insets](api:core::Insets)
