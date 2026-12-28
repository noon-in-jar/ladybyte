# CheckBox

[CheckBox](api:ui::CheckBox) is an independent binary choice with an
optional caption and mixed presentation. Available in SDL native, Web, UIKit and AppKit.

## Imperative C++

```cpp
auto& check = panel.createElement<ui::CheckBox>("Remember me", false);
check.setChecked(true);
check.setIndeterminate(true);  // show the mixed marker without changing checked()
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

`defaultChecked()` reports the authored initial/default state used by
CSS `:default`. The constructor's checked argument initializes both
states. `setDefaultChecked(bool)` changes only the default; it is
silent, leaves the live value intact, and does not reset a form.
Declarative C++ supports `.defaultChecked(true)` and
`.bindDefaultChecked(state)`; LBX uses the ordinary
`defaultChecked={initial.get()}` expression. Set `checked` separately
when both states should change.


Click/release over the control or press Space/Enter while focused to
toggle. Read `checked()`; `setChecked(bool)` and
`setIndeterminate(bool)` are silent. The mixed flag is independent:
setting checkedness does not clear it. A genuine activation clears the
flag and toggles checkedness once, emitting one typed boolean change
event. Disabled controls do not activate. Mixed presentation matches
CSS `:indeterminate` instead of `:checked`, even when `checked()`
is true. Form serialization still uses the stored boolean.

Declarative C++ supports `.indeterminate(true)` and
`.bindIndeterminate(mixedState)`. LBX may use a literal or a reactive
expression, e.g.:

```cpp
<CheckBox checked={selected.get()} indeterminate={mixed.get()}
  onChange={[selected,mixed](const ladybyte::ui::CheckedChanged& e) {
    selected.set(e.checked); mixed.set(false);
  }}>Select all</CheckBox>
```

The binding is one-way; clear the application's bound mixed state in the
change handler if it is the source of truth. See [Switch](Switch.md) for
an alternative presentation and [RadioButton](RadioButton.md) for
exclusive selection.

Web uses a keyboard-activatable button with checkbox role and aria-checked (including mixed).
The shared model owns the value; a programmatic update never emits CheckedChanged.

UIKit projects a UIButton caption and square/checkmark/minus system symbols, with selected or mixed accessibility state. Touch activation uses the same model and event. UIKit supports [basic CSS](Styles.md#uikit-css-foundation); hardware keyboard traversal and device/VoiceOver verification remain pending.

AppKit uses an NSButton checkbox with its native mixed state when enabled by the shared model, silent programmatic updates and typed user change events. Apple runtime validation is pending.
