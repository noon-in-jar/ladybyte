# TextLayout

Stores the logical size and visual [glyph runs](GlyphRun.md) returned by
[TextLayoutEngine](TextLayoutEngine.md). Use size for measurement and reuse
the same runs for painting so line breaks and advances agree.

```cpp
text::TextLayoutEngine engine;
text::TextLayout empty{};
auto caption = engine.layout("Details", {}, 200);
graphics::DisplayList commands;
graphics::Canvas canvas(commands);
canvas.drawText(caption, {0, 0}, {24, 35, 40});
canvas.drawText(caption, {0, caption.size.height}, {80, 90, 110});
```

An empty layout emits no commands. Canvas copies each run, retaining the
resolved font. Recompute the layout after changing text, font or wrapping width.
The recorded font handles belong to this process.

[API Reference](api:text::TextLayout)
