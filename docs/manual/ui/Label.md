# Label

Measures UTF-8 through [TextLayoutEngine](../text/TextLayoutEngine.md) and paints the cached layout clipped to its content rectangle.

## Example

```cpp
ui::Label label("Ready");
label.setText("سلام");
label.setFont({"Sans", 16, true, false});
```

## Declarative C++ and LBX

`Label("Ready").css("font-size:16px")` sets fixed text.
`Label().bindText(status)` binds a `State<std::string>`.

```cpp
inline auto StatusLabel(State<std::string> status) {
  return <Label bind:text={status} css="font-size:16px;color:#174693" />;
}
```

The text, bound text, visibility and common CSS properties are available
on the SDL native and Web backends. UIKit supports the same text, bound text and visibility properties with a native UILabel and system typography; UIKit supports the [basic CSS subset](Styles.md#uikit-css-foundation). Native font setters and input APIs are not portable.

## Behavior and constraints

Text and font changes invalidate layout. Without an override the theme supplies the font. Text starts at the left content edge and is vertically centered. Labels receive [input events](Input.md) and support [scrolling](Element.md).


AppKit implements a native wrapping NSTextField label with shared reactive text, visibility and supported CSS typography. Apple runtime validation is pending.

[API Reference · ui::Label](api:ui::Label)


## Rich inline text

Label and the semantic text blocks accept nested formatting in LBX or an
owned C++ RichText via setRichText. Inline hyperlinks publish typed `LinkActivated` events and can be handled using `onLinkActivated`. See [rich inline text](SemanticElements.md#rich-inline-text) for supported tags, attributes, and platform constraints.

## Automatic writing direction

By default text direction follows the first strong directional character in
each paragraph, independent of the application's layout locale. An explicit
widget direction or author CSS overrides automatic direction. See
[reading direction](Context.md#reading-direction) for platform behavior,
neutral text and limitations.
