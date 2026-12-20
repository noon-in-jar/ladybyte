# Surface

Main-thread view of a live window by ID. Every operation reacquires SDL software pixels, including after resize.

## Example

```cpp
graphics::Surface surface(window);
auto pixels = surface.getSize();
if (!pixels || !surface.clear({0, 0, 0})) return 1;
if (!surface.fillRect({0, 0, 80, 60}, {255, 90, 60})) return 1;
if (!surface.present()) return 1;
```

## Behavior and constraints

Fills replace values. SDL clips positive rectangles with representable right and bottom edges. Redraw after resize. Discard the view on closure and avoid mixing with an SDL renderer or 3D context. Inspect error code and message on failure. See the [frame recipe](../../cookbook/Frame.md).

[API Reference · graphics::Surface](api:graphics::Surface)
