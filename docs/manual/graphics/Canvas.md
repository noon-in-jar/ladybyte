# Canvas

Records logical operations into a borrowed [DisplayList](DisplayList.md). Save and restore scope clipping and transforms.

## Example

```cpp
graphics::DisplayList list;
graphics::Canvas canvas(list);
canvas.save();
canvas.translate({4, 8});
canvas.transform(core::Transform2D{.rotation = 0.1f});
canvas.clipRect({0, 0, 180, 90});
canvas.drawRect({0, 0, 160, 80}, {{24, 36, 48}});
canvas.drawRoundedRect({1, 1, 158, 78}, 6,
  {{255, 255, 255, 180}, 2, graphics::PaintStyle::Stroke});
text::TextLayoutEngine engine;
canvas.drawText(engine.layout("Ready"), {10, 10}, {255, 255, 255});
canvas.restore();
```

## Behavior and constraints

Fill is the default. Stroke uses the supplied width. Colors are straight-alpha sRGB bytes. Text emits one command per shaped run. Balance saves and restores before playback.

[API Reference · graphics::Canvas](api:graphics::Canvas)

## Vector drawing and raster sources

A [Path](api:graphics::Path) stores contours made with `moveTo`, `lineTo`,
`curveTo` (two controls and the endpoint) and `close`. Record it with
`drawPath`. The convenience calls are `drawLine`, `drawPolygon`, `drawCircle`
and `drawEllipse`. Lines always stroke. Shapes use the paint style.

```cpp
graphics::Paint paint{};
paint.gradient = graphics::LinearGradient{{0, 0}, {100, 0},
  {{0, {255, 0, 0}}, {1, {0, 0, 255}}}};
canvas.drawRect({0, 0, 100, 30}, paint);
paint.gradient = graphics::RadialGradient{{50, 50}, 15,
  {{0, {255, 255, 255}}, {1, {0, 0, 0}}}};
canvas.drawCircle({50, 50}, 15, paint);
```

Stops use normalized offsets. A gradient overrides the solid color. Set
`opacity` between zero and one and `composite` to Over, Source or Add.
Stroke settings include cap, join, alternating on/off dash lengths and
dashOffset. Invalid dash patterns can cause playback failure. Brushes
and paths are copied into commands. [Images](../ui/Image.md) use shared
ownership and pixel source rectangles.
