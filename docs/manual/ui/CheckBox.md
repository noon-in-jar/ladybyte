# CheckBox

[CheckBox](api:ui::CheckBox) is an independent binary choice with an
optional caption. Available in SDL native, Web and UIKit UI.

## Imperative C++

```cpp
auto& check = panel.createElement<ui::CheckBox>("Remember me", false);
check.setChecked(true);
auto connection = check.events.subscribe<ui::CheckedChanged>(
  [](const ui::CheckedChanged& event) { /* use event.checked */ });
```

## Declarative C++ and LBX

`CheckBox("Remember me").bindChecked(remember).onChange(changed)`
uses a boolean state. The binding is one-way; update the state in the
change callback.

```cpp
inline auto RememberField(State<bool> remember) {
  return <CheckBox bind:checked={remember}
    onChange={[remember](const ladybyte::ui::CheckedChanged& event) {
      remember.set(event.checked);
    }}>Remember me</CheckBox>;
}
```

## Behavior and constraints

Click/release over the control or press Space/Enter while focused to
toggle. Read `checked()`; `setChecked(bool)` is silent. The typed
change event carries the new boolean. See [Switch](Switch.md) for
an alternative presentation and [RadioButton](RadioButton.md) for
exclusive selection.

Web uses a keyboard-activatable button with checkbox role and aria-checked.
The shared model owns the value; a programmatic update never emits CheckedChanged.

UIKit projects a UIButton caption and square/checkmark system symbols, with the selected accessibility trait reflecting checked state. Touch activation uses the same model and event. UIKit supports [basic CSS](Styles.md#uikit-css-foundation); hardware keyboard traversal and device/VoiceOver verification remain pending.

AppKit uses a native NSButton checkbox with the same silent programmatic state and typed user change events. Apple runtime validation is pending.
