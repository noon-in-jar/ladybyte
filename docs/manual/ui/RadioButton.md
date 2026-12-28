# RadioButton

[RadioButton](api:ui::RadioButton) selects at most one item among direct
siblings in the same group. Available in SDL native, Web and UIKit UI.

## Imperative C++

```cpp
auto& left = panel.createElement<ui::RadioButton>("Left");
auto& right = panel.createElement<ui::RadioButton>("Right");
left.setGroup("channel");
right.setGroup("channel");
left.setChecked(true);
auto connection = right.events.subscribe<ui::CheckedChanged>(
  [](const ui::CheckedChanged& event) { /* event.checked is true */ });
```

## Declarative C++ and LBX

Use `RadioButton("Left").group("channel").checked(true)`.
Group members must share their immediate parent.

```cpp
inline auto ChannelOptions() {
  return <Panel>
    <RadioButton group="channel" checked>Left</RadioButton>
    <RadioButton group="channel">Right</RadioButton>
  </Panel>;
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


The default group name is empty; a group can initially have no selection.
Set the group before checking a button. Activating a checked radio does
not uncheck it. Selecting a different radio silently clears its peers;
only the newly selected radio emits `CheckedChanged`. With
`bind:checked`, update the application model for the entire group when
a radio changes rather than expecting the peers to emit events.

Web uses a keyboard-activatable button with radio role and aria-checked.
The C++ model, not an HTML form name, enforces sibling-local grouping.
Tab, Enter and Space work; full spatial radio-group navigation and
Ladybyte FocusScope are not implemented on Web.

UIKit projects a UIButton with circle/filled-circle system symbols and selected accessibility state. Group membership stays in C++, not in UIKit; only direct logical siblings are excluded, including children of a Toolbar. UIKit supports [basic CSS](Styles.md#uikit-css-foundation); hardware keyboard traversal and device/VoiceOver verification remain pending.

AppKit uses a native NSButton radio control. The shared C++ sibling-local grouping model, not global native grouping, owns selection. Apple runtime validation is pending.
