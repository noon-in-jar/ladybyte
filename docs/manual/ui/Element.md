# Element

Every widget derives from [Element](api:ui::Element). Use it directly for
a box with text, or use a [Panel](Panel.md) to own children. Include
`<ladybyte/ui/element.h>` for this class or `<ladybyte/ui.h>` for the
common widgets and context.

## Text and events

```cpp
ui::Context tree;
tree.resize({360, 240});
auto& panel = tree.createElement<ui::Panel>();
panel.setText("Downloads");
auto& status = panel.createElement<ui::Element>();
status.setText("Ready");
status.setCss("padding: 8px; background: #e6e9ef");
auto input = status.events.subscribe<ui::Input>([&](const ui::Input& event) {
  if (event.action == ui::Action::Down) status.setText("Selected");
});
```

The root and detached nodes have a null `parent()`. Each attached child
borrows its owning panel. All elements accept UTF-8 text, including
panels, toolbars and buttons. A panel places its text above its children.
Text, font and [CSS](Styles.md) updates invalidate layout.

Keep the connection alive. [Input](Input.md) is published synchronously
before default handling on each target. Observers do not consume input.
Override `onEvent` and return true to stop bubbling. Buttons consume their
own activation events. Hiding or disabling a subtree clears its input
targets. Defer removal and root replacement until dispatch returns.

## Declarative C++ and LBX

On native UI, `Element<ui::Element>().text("Ready").css("padding:8px")`
describes a plain element. Prefer the standard [Label](Label.md) for
portable text and [Panel](Panel.md) for portable children.

```cpp
inline auto StatusBox() {
  using namespace ladybyte;
  return <Panel css="padding:8px;background:#e6e9ef">
    {Element<ui::Element>().text("Ready")}
  </Panel>;
}
```

The generic typed factory and custom drawing hooks are native-only;
Web and UIKit use the shared portable widget implementation. A generic Element is available imperatively there, but portable text should use Label; native custom drawing and the generic typed declarative factory remain SDL-specific.

## Direction

Use `element.setDirection(ui::Direction::RightToLeft)` for a subtree, or
`element.setDirection(std::nullopt)` to inherit. The declarative C++ builder
also accepts `.direction(ui::Direction::RightToLeft)`. LBX may use inline
`css="direction: rtl"` or a stylesheet. CSS on the same element takes
precedence over the presentation direction. See [Context](Context.md#reading-direction)
for layout and locale behavior.

## Scrolling

```cpp
panel.setScrollable(true);
for (int i = 0; i < 30; ++i) panel.createElement<ui::Label>("File");
tree.layout();
panel.scrollTo({0, 60});
tree.layout();
auto offset = panel.scrollOffset();
auto limit = panel.scrollLimit();
```

Scrolling is opt-in. SDL elements measure without a viewport constraint
on enabled axes, clip content to the viewport, and clamp offsets to the
actual overflow. Use `overflow-y: auto; overflow-x: hidden` to scroll
vertically while measuring text at the available width. Explicit newlines
still break text. Positive offsets move the
viewport right and down. Call `scrollTo` after layout establishes the
range. It returns true when the offset changes. Layout updates child
bounds for hit testing and clamps offsets again after resize.

Wheel input targets the element under the pointer. When it cannot move
farther, an ancestor can scroll. SDL panels provide draggable scrollbars
automatically on overflowing axes. At the window root their thickness is
reserved before content measurement; nested automatic tracks overlay. Use `scrollbar-width: none` to hide the
tracks without disabling wheel or programmatic scrolling. Explicit native
[ScrollBar](ScrollBar.md) children remain supported.
Touch scrolling is not implemented here. For a vertically scrolling list, constrain its height
and give its children a width if they need wrapping.

## Custom elements

Measurement caches the desired size. Arrangement assigns final bounds.
For custom drawing, call the base measurement and painting methods to
retain text layout and styling. Invalidate layout for geometry changes
and paint for visual changes.
