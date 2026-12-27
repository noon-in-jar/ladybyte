# ColorPicker

[ColorPicker](api:ui::ColorPicker) chooses a color using the existing SDL palette, browser color input,
UIKit UIColorWell or AppKit NSColorWell. It displays any `ui::Color`
supplied by the application using platform rendering.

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
On SDL, click or Space/Enter opens the palette; arrows move the highlight and
Home/End select its first/last positions. Click or Space/Enter commits;
Escape or lost focus cancels. Only changed values emit ColorChanged.
Allow at least 72 logical units of field width and popup height.
SDL is a fixed palette. Web ordinary color input displays RGB and commits
opaque sRGB; programmatic alpha remains in the C++ model until the user
chooses a new value. The Apple color wells use system chooser presentation;
UIKit requests alpha editing explicitly. SDL-specific `isOpen()` is not
available on platform pickers. Actual Apple runtime requires verification.
