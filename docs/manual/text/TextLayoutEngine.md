# TextLayoutEngine

Owns a Pango font map. Pango and HarfBuzz select fallback faces and shape UTF-8 into visual [runs](GlyphRun.md).

## Example

```cpp
text::TextLayoutEngine engine;
auto single = engine.layout("Ready");
text::FontDescriptor font{"Sans", 16, true, true};
auto wrapped = engine.layout("Hello سلام", font, 120);
auto size = wrapped.size;
```

## Behavior and constraints

Defaults to Sans 14, regular and upright. Set bold and italic independently. Negative width removes the constraint. Invalid UTF-8, embedded NUL or invalid size throws std::invalid_argument. Installed fonts affect metrics and fallback.

[API Reference · text::TextLayoutEngine](api:text::TextLayoutEngine)

The byte count must fit in an int. Use a finite width. Nonnegative widths
and font sizes must be below `INT_MAX / PANGO_SCALE`. Font map creation and
font resolution can throw `std::runtime_error`.
