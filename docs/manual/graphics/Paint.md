# Paint

Describes the color and coverage of a [Canvas](Canvas.md) rectangle. The
recorder copies it into each command. Later changes affect new commands only.

```cpp
graphics::Paint fill{{22, 27, 38}};
graphics::Paint outline{{240, 90, 80, 128}, 2, graphics::PaintStyle::Stroke};
graphics::DisplayList commands;
graphics::Canvas canvas(commands);
canvas.drawRect({0, 0, 100, 40}, fill);
canvas.drawRoundedRect({1, 1, 98, 38}, 4, outline);
```

Fill covers the interior. Stroke uses the supplied logical width, defaulting
to one. The color uses straight alpha and sRGB bytes. Omitted alpha is 255.
[CairoRenderer](CairoRenderer.md) composites onto an opaque frame. Immediate
[Surface](Surface.md) operations take a color directly and replace pixels.

[API Reference](api:graphics::Paint)
