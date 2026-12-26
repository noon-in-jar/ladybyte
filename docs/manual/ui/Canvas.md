# Canvas

[Canvas](api:ui::Canvas) is a focusable leaf. Its painter borrows a
[graphics recorder](../graphics/Canvas.md) for one call on the UI thread.
Canvas and its native drawing callbacks are not yet available on Web.
Use logical units. The host applies display scaling at playback.

```cpp
auto& area = panel.createElement<ui::Canvas>();
area.setMeasure([](ui::Size) { return ui::Size{240, 80}; });
area.setPainter([](graphics::Canvas& pen, ui::Size size) {
  pen.drawLine({0, 0}, {size.width, size.height}, {{30, 65, 125}, 2});
});
```

With the declarative namespace in scope, use
`Canvas().onMeasure(measure).onPaint(paint)` or the equivalent LBX.

```cpp
<Canvas ref={area} onMeasure={measure} onPaint={paint}
  on:PointerDown={start} on:PointerMove={drag} on:PointerUp={finish} />
```

The callbacks receive the available content size and the assigned content
size respectively. Measurement can be unbounded. The default intrinsic
size is zero. Set dimensions via CSS, a box or a measurement callback.
Padding and scrolling affect the origin. Drawing is clipped to the content
box. Balance every additional save and restore inside the painter.

Use `globalToLocal(event.position)` and `localToGlobal(point)` on the mounted
element. Press captures the pointer automatically until release or cancellation.
Call `releasePointer()` to end early or `capturePointer()` while hovered.
Subscribe to `ui::Input` for keyboard and cancellation notifications.

Read reactive state while rendering a component and capture the resulting
value in the painter. Reads made only during painting do not register
dependencies. For imperative changes, call `invalidatePaint()` or
`invalidateLayout()` when the intrinsic size changes.
