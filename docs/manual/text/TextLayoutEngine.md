# TextLayoutEngine

Owns a Pango font map. Pango and HarfBuzz select fallback faces and shape UTF-8 into visual [runs](GlyphRun.md).

## Example

```cpp
text::TextLayoutEngine engine;
auto single = engine.layout("Ready");
text::FontDescriptor font{"Sans", 16, true, true};
auto wrapped = engine.layout("Hello سلام", font, 120);
auto size = wrapped.size;
auto metrics = engine.fontMetrics(font);
```

## Behavior and constraints

Defaults to Sans 14, regular and upright. Set bold and italic independently. Negative width removes the constraint. Invalid UTF-8, embedded NUL or invalid size throws std::invalid_argument. Installed fonts affect metrics and fallback.

[API Reference · text::TextLayoutEngine](api:text::TextLayoutEngine)

The byte count must fit in an int. Use a finite width. Nonnegative widths
and font sizes must be below `INT_MAX / PANGO_SCALE`. Font map creation and
font resolution can throw `std::runtime_error`.

## Unshaped font measurements

`fontMetrics()` returns the selected face's x-height, cap-height, ascent,
descent and natural font line height, plus the advances of the zero and
water ideograph glyphs. It uses the layout engine's Pango font map
and HarfBuzz metrics, without shaping a string. The glyph advances
use the fallback face that can actually render each character. Missing
metrics remain absent, not a guessed width. Values are in logical units.
The bounded cache is shared by engine copies, keyed by size/family/style
and cleared when the font-map serial or default language changes.

This measurement API is a foundation for native CSS font-metric units;
it does not itself enable new stylesheet units or define CSS line-height.
