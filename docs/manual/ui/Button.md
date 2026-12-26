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

## Declarative C++ and LBX

Use `Button("Save").onClick(save)` with a nullary callback or one that
accepts `const ui::Clicked&`. A declarative tree owns the event
connection. Native and Web support the same button description.

```cpp
inline auto SaveButton(std::function<void()> save, State<bool> canSave) {
  return <Button bind:enabled={canSave} onClick={save}
    css="padding:8px;border-radius:6px">Save</Button>;
}
```

## Behavior and constraints

Attach the button to a context for input. Release a captured pointer over the button to activate. Release outside to cancel. Focused Enter and Space activate on nonrepeat key down. Retain the connection and defer removal until dispatch finishes.

[API Reference · ui::Button](api:ui::Button)
