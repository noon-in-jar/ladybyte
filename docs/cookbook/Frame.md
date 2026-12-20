# Draw a frame after polling events

With a live [Context](../manual/platform/Context.md) and a window ID, call
this helper once per iteration of a single-window loop. Stop on closure or
failure. Include `<ladybyte/platform.h>`, `<ladybyte/graphics.h>` and `<iostream>`.

```cpp
bool frame(ladybyte::platform::Context& context, ladybyte::platform::WindowId id) {
  context.pollEvents();
  auto* window = context.getWindow(id);
  if (!window) return false;
  ladybyte::graphics::Surface surface(*window);
  auto result = surface.clear({22, 27, 38});
  if (result) result = surface.fillRect({32, 24, 160, 96}, {239, 106, 74});
  if (result) result = surface.present();
  if (!result) std::cerr << result.error().message << '\n';
  return result.has_value();
}
```

Expect a coral rectangle on a dark background. Resize the window and check
that the offset remains 32 by 24 pixels. For logical coordinates use
[CairoRenderer](../manual/graphics/CairoRenderer.md).
See [Surface signatures](api:graphics::Surface).
