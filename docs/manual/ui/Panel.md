# Panel

Stacks owned children vertically by default. Choose horizontal orientation and a gap in logical units for a row.

## Example

```cpp
ui::Panel column;
auto row = std::make_unique<ui::Panel>(ui::Orientation::Horizontal, 8);
row->add(std::make_unique<ui::Label>("Name"));
auto& child = column.add(std::move(row));
auto detached = column.remove(child);
column.add(std::move(detached));
```

## Behavior and constraints

Add requires a detached non-null child and rejects cycles. Removal returns ownership or null for a non-child. Defer removal during input. Measurement combines visible children and spacing. Arrangement respects [Box](Box.md). Overflow clips without scrolling or shrink.

[API Reference · ui::Panel](api:ui::Panel)
