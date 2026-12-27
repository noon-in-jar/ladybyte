# Canvas

[Canvas](api:ui::Canvas) is a focusable leaf. Its painter borrows a
[graphics recorder](../graphics/Canvas.md) for one call on the UI thread.
The same imperative and LBX callback APIs are available on SDL (Windows,
macOS, Linux and Android), AppKit, UIKit and Web. SDL uses Cairo; UIKit
and AppKit project the drawing into a native CoreGraphics view; Web uses
a real HTML canvas and Canvas2D. Application code remains C++, including
on Web. Use logical units. The host applies display scaling at playback.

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


## Portable sprites and tile maps

Record a reusable immutable, premultiplied ARGB image and sample its source
rectangle with nearest-neighbor filtering for pixel art. A display list keeps
the image alive until the frame is released. The Web adapter batches an entire
frame and deduplicates its image resources within the frame.

```cpp
using namespace ladybyte;
auto sprite = std::make_shared<const graphics::ImageData>(
    core::Size<int>{2, 2},
    std::vector<std::uint32_t>{0xff8bab72, 0xff547d55, 0xff547d55, 0xff8bab72});
auto& canvas = panel.createElement<ui::Canvas>();
canvas.setMeasure([](ui::Size available) {
    return ui::Size{std::min(320.f, available.width), 180};
});
canvas.setPainter([sprite](graphics::Canvas& pen, ui::Size size) {
    pen.save();
    pen.clipRect({0, 0, size.width, size.height});
    pen.drawImage(sprite, {0, 0, 2, 2}, {16, 16, 32, 32},
                  1, graphics::Filter::Nearest);
    pen.restore();
});
```

All portable backends replay rectangles (including rounded rectangles),
ellipses, paths, lines, translations and affine transforms, rectangular
clipping, stroke styles and dashes, solid and gradient paints, blending,
and cropped premultiplied image data. Explicit save/restore pairs must
balance; a portable frame rejects unbalanced recordings rather than
altering the host view's graphics state. Pixel-art sampling applies to
images, not general antialiased vector primitives. Source blending at
antialiased edges may differ among Cairo, CoreGraphics and Canvas2D.

The painter receives the actual padded content size in logical units.
Use `invalidatePaint()` after changing an imperative painter's inputs,
`invalidateLayout()` when its measurement changes, and use reactive
values captured during declarative rendering for LBX. Measurement and
painting must not mutate widget ownership. Web batches invalidations on
animation frames and observes size changes; its backing store uses device
pixel ratio within a bounded maximum allocation. Apple views request a
native redraw. CSS dimensions and authored padding remain on the host.

Typed PointerDown, PointerMove and PointerUp events and the general Input
dispatcher are available; use `globalToLocal(event.position)` for hit testing.
Mouse/touch gestures are single-primary-pointer; Web captures on press,
SDL uses its native capture, AppKit routes the mouse gesture to the view
and UIKit routes the active touch. Keyboard input is projected through the
host's native focus. Directional keys belong to a focused Canvas; Tab retains host focus traversal. Portable explicit capture succeeds only during an active pointer gesture. Custom cross-platform focus scopes, multiple pointers,
pressure, IME composition, gamepad policy and portable glyph-run drawing
are not part of this stage. In particular `graphics::Canvas::drawText`
requires native SDL's Pango glyph shaping; use a shared Label or rich text
widget for portable text. Apple and desktop Windows/device runtime testing
requires their actual SDK and hardware.

The generated FeatureLab includes a Canvas tile-map page: tap the terrain or
use arrow keys/buttons to move a nearest-neighbor sprite. The same painter
and LBX source build against each renderer.
