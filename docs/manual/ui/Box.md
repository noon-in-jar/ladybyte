# Box

Describes child limits, outer margins, expansion and cross-axis alignment for a [Panel](Panel.md).

## Example

```cpp
ui::Label label("Status");
for (auto align : {ui::Align::Start, ui::Align::Center,
                   ui::Align::End, ui::Align::Stretch}) {
  label.setBox({.limits = {{20, 10}, {180, 60}},
                .margin = {4, 2, 4, 2}, .expand = true, .align = align});
}
label.setBox({});
```

## Behavior and constraints

Defaults are zero minimum, infinite maximum, no margins or expansion and Stretch. Invalid limits throw std::invalid_argument. Expansion shares spare main-axis space. Alignment places the child across that axis.

[API Reference · ui::Box](api:ui::Box)
