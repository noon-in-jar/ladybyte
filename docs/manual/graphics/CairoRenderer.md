# CairoRenderer

Replays a [DisplayList](DisplayList.md) into a fresh opaque RGB24 image and uploads it to a [Surface](Surface.md).

## Example

```cpp
graphics::CairoRenderer renderer;
auto frame = renderer.render(list, surface);
if (!frame || !surface.present()) return 1;
auto scaled = renderer.render(list, surface, 2.f, {20, 24, 32});
if (!scaled || !surface.present()) return 1;
```

## Behavior and constraints

Defaults to scale one and white. Supply a finite positive scale once, leaving geometry in logical units. Whole-frame replacement overwrites earlier immediate fills. Present separately after success.

[API Reference · graphics::CairoRenderer](api:graphics::CairoRenderer)
