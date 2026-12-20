# Label

Measures UTF-8 through [TextLayoutEngine](../text/TextLayoutEngine.md) and paints the cached layout clipped to its content rectangle.

## Example

```cpp
ui::Label label("Ready");
label.setText("سلام");
label.setFont({"Sans", 16, true, false});
```

## Behavior and constraints

Text and font changes invalidate layout. Without an override the theme supplies the font. Text starts at the left content edge and is vertically centered. Labels receive [input events](Input.md) and support [scrolling](Element.md).

[API Reference · ui::Label](api:ui::Label)
