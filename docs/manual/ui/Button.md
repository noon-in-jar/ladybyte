# Button

Interactive [Label](Label.md) with centered text. The clicked dispatcher publishes Clicked synchronously.

## Example

```cpp
ui::Button button("Save");
int saves = 0;
auto click = button.clicked.subscribe<ui::Clicked>(
  [&](const auto&) { ++saves; });
button.setEnabled(false);
button.setEnabled(true);
```

## Behavior and constraints

Attach the button to a context for input. Release a captured pointer over the button to activate. Release outside to cancel. Focused Enter and Space activate on nonrepeat key down. Retain the connection and defer removal until dispatch finishes.

[API Reference · ui::Button](api:ui::Button)
