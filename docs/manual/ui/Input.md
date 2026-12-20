# Input

Carries pointer coordinates or a layout key code, modifiers and repeat flag through [Context](Context.md).

## Example

```cpp
ui::Context tree;
using A = ui::Action;
for (auto action : {A::Move, A::Down, A::Up, A::Leave})
  tree.dispatchEvent(ui::Input{action, {10, 10}});
tree.dispatchEvent(ui::Input{A::KeyDown, {}, 32, false});
tree.dispatchEvent(ui::Input{A::KeyUp, {}, 32});
tree.dispatchEvent(ui::Input{A::Cancel});
```

For a wheel event, `position` is the pointer location and `delta` is the requested scroll distance in logical units. The host maps one wheel unit to 36 logical units. See [scrolling](Element.md).

## Behavior and constraints

Install a root to receive input. Down captures the pointer and requests [focus](FocusManager.md) for the nearest focusable ancestor or the hit widget itself. Move tracks hover while capture keeps delivery. Up releases capture. Enter/Leave and Focus/Blur notify changes. Cancel clears hover, focus and capture. Delivery bubbles until consumed. [MenuBar](MenuBar.md) shortcuts get first chance at key down. Other key events target focus and carry no composition text.

[API Reference · ui::Input](api:ui::Input)
