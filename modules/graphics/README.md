# Graphics

Link `ladybyte::graphics` or `ladybyte::ladybyte` and include
`<ladybyte/graphics.h>`. The graphics target links the platform module.
Use immediate pixel fills or record a [logical frame](../../docs/ui.md) with
`Canvas` and play it through `CairoRenderer`. Both use SDL3 software surfaces.

## Draw a frame

Create a `Surface` from a live platform window. Draw on the main thread and
call `present()` once after all drawing operations for the frame.

```cpp
#include <ladybyte/graphics.h>

ladybyte::core::Result<void, ladybyte::graphics::Error>
drawFrame(ladybyte::platform::Window& window) {
  ladybyte::graphics::Surface surface(window);
  if (auto result = surface.clear({22, 27, 38}); !result) {
    return result;
  }
  if (auto result = surface.fillRect({32, 24, 160, 96}, {239, 106, 74}); !result) {
    return result;
  }
  return surface.present();
}
```

- `getSize()` returns the surface dimensions in pixels. These can differ
  from the logical window dimensions on a high-density display.
- Rectangles use `{x, y, width, height}` with the origin at the top left.
  SDL clips drawing at the surface edges. Dimensions must be positive
  and the right and bottom edges must fit in an `int`.
- Operations return a result. On failure, inspect `result.error().code`
  and `result.error().message`.

## Ownership and resizing

A surface stores the window ID. It does not own the window or any pixels.
Reuse it while the window is alive. After polling events, check that the
window still exists before drawing. Discard its surface when it closes.

SDL invalidates the [window surface](https://wiki.libsdl.org/SDL3/SDL_GetWindowSurface)
on resize. Each operation looks up the current surface. Redraw the whole
frame after a resize. Avoid combining this API with an SDL renderer or a 3D
graphics context on the same window.

Platform and graphics must use the same SDL runtime. When supplying SDL
for shared builds, use a shared SDL3 library so both modules see the same
window registry.
