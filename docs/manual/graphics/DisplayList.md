# DisplayList

Owns an ordered vector of draw commands including copied glyph runs. A [Canvas](Canvas.md) appends to it.

## Example

```cpp
graphics::DisplayList list;
graphics::Canvas canvas(list);
canvas.drawRect({0, 0, 8, 8}, {{255, 0, 0}});
if (!list.empty()) {
  auto commands = list.commands();
}
list.clear();
```

## Behavior and constraints

The returned span borrows storage. Finish reading before appending, clearing or destroying the list. Clear between independent frames. Replay through [CairoRenderer](CairoRenderer.md).

[API Reference · graphics::DisplayList](api:graphics::DisplayList)
