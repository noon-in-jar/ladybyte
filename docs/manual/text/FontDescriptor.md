# FontDescriptor

Requests a family, logical size and face style. The [layout engine](TextLayoutEngine.md)
sets an absolute Pango size and selects faces using the installed font map.

```cpp
text::FontDescriptor regular{};
text::FontDescriptor bold{"Sans", 14, true, false};
text::FontDescriptor italic{"Serif", 18, false, true};
text::FontDescriptor both{"Sans", 16, true, true};
text::TextLayoutEngine engine;
auto title = engine.layout("Overview", both);
both.lineHeight = text::LineHeight{text::LineHeight::Kind::Factor, 1.5f};
auto spaced = engine.layout("First\nSecond", both);
```

Defaults are Sans, 14, regular and upright. Use a finite positive size
representable in Pango units. A requested family can resolve to several faces
within one string. Inspect the returned [glyph runs](GlyphRun.md) for the actual
font handles. An optional line-height uses normal font metrics, an inherited
unitless size factor, or an absolute logical length. The SDL/Pango layout
uses the explicit line height in its multiline extents and line baselines.
A [Label](../ui/Label.md) can override its theme with this descriptor.

[API Reference](api:text::FontDescriptor)
