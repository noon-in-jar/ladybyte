# Separator

[Separator](api:ui::Separator) draws a passive one-unit rule. It is
available on SDL native, Web and UIKit. A horizontal rule separates rows in a vertical
panel; a vertical rule separates children of a toolbar.

## Imperative C++

```cpp
panel.createElement<ui::Separator>();
auto& toolbar = panel.createElement<ui::Toolbar>();
toolbar.createElement<ui::Button>("Open");
toolbar.createElement<ui::Separator>(ui::Orientation::Vertical);
toolbar.createElement<ui::Button>("Save");
```

## Declarative C++ and LBX

Use `Separator(ladybyte::ui::Orientation::Horizontal)` in a panel.
The zero-argument C++ factory `Separator()` describes a menu separator,
not a layout widget.

```cpp
inline auto SeparatedTools() {
  return <Toolbar>
    <Button>Open</Button>
    <Separator orientation={ladybyte::ui::Orientation::Vertical} />
    <Button>Save</Button>
  </Toolbar>;
}
```

In LBX a direct child of `Menu` produces the menu separator instead;
a layout separator defaults to horizontal elsewhere. See [MenuBar](MenuBar.md).
Separators have no value or input events and never take keyboard focus.
Web exposes the separator role and its orientation; CSS colors the central rule.
UIKit projects a passive one-point UIView using the system separator color.
Its dimensions respect the shared Box constraints and [basic CSS](Styles.md#uikit-css-foundation);
actual device layout remains unverified.

AppKit uses NSBox separator styling and the shared orientation property. Apple runtime validation is pending.
