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
connection. Native, Web and the initial UIKit backend support the same button description and typed click event. UIKit renders a native UIButton; UIKit supports the [basic CSS subset](Styles.md#uikit-css-foundation). Its default neutral fill and text colors are independent; `color` changes the foreground, while `background-color` (including `transparent`) changes the button surface.

```cpp
inline auto SaveButton(std::function<void()> save, State<bool> canSave) {
  return <Button bind:enabled={canSave} onClick={save}
    css="padding:8px;border-radius:6px">Save</Button>;
}
```

## Behavior and constraints

Attach the button to a context for input. On the SDL native backend, release a captured pointer over the button to activate; release outside to cancel. Focused Enter and Space activate on nonrepeat key down there. Web uses browser input and UIKit uses its primary action callback. Retain the connection and defer removal until dispatch finishes.


AppKit uses an NSButton, native default bezel, and native Glass bezel for toolbar buttons on compatible macOS 26+ SDK/OS. Explicit CSS fill/frame replaces the push-button bezel; clearing it restores the native appearance. See [AppKit CSS](Styles.md#appkit-css-foundation). Apple runtime validation is pending.

[API Reference · ui::Button](api:ui::Button)
