# ColorPicker

[ColorPicker](api:ui::ColorPicker) chooses a color from a native
four-by-four palette. It displays any `ui::Color` supplied by the
application. Not yet available on Web.

## Imperative C++

```cpp
auto& color = panel.createElement<ui::ColorPicker>(ui::Color{255, 0, 0});
color.setValue(ui::Color{30, 65, 125});
auto connection = color.events.subscribe<ui::ColorChanged>(
  [](const ui::ColorChanged& event) { /* use event.value */ });
```

## Declarative C++ and LBX

`ColorPicker().bindValue(color).onChange(changed)` accepts a
`State<ladybyte::ui::Color>`.

```cpp
inline auto InkField(State<ladybyte::ui::Color> color) {
  return <ColorPicker bind:value={color}
    onChange={[color](const ladybyte::ui::ColorChanged& event) {
      color.set(event.value);
    }} />;
}
```

## Behavior and constraints

The initial value is opaque black. Programmatic values are 8-bit RGBA,
including colors outside the 16 opaque swatches, and are applied silently.
Click or Space/Enter opens the palette; arrows move the highlight and
Home/End select its first/last positions. Click or Space/Enter commits;
Escape or lost focus cancels. Only changed values emit ColorChanged.
Allow at least 72 logical units of field width and popup height.
This is a fixed palette, not a full color wheel or opacity editor.
