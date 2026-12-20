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
