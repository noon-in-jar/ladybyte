# GlyphRun

A visual segment retains its resolved font and baseline origin relative to the layout top left.

## Example

```cpp
text::TextLayoutEngine engine;
for (const auto& run : engine.layout("سلام").runs) {
  for (const auto& glyph : run.glyphs) {
    auto byte = glyph.cluster;
    auto advance = glyph.advance;
  }
}
```

## Behavior and constraints

Cluster offsets are absolute UTF-8 bytes and may decrease for right-to-left text. Each PositionedGlyph holds a font-specific ID, offset and advance. Shared font handles are process-local. Pass the entire layout to [Canvas](../graphics/Canvas.md) to retain run positioning.

[API Reference · text::GlyphRun](api:text::GlyphRun)
