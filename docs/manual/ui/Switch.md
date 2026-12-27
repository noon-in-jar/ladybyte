# Switch

[Switch](api:ui::Switch) presents a binary choice as a sliding
thumb. It uses the same boolean value and events as [CheckBox](CheckBox.md).
Available in SDL native, Web and UIKit.

## Imperative C++

```cpp
auto& monitor = panel.createElement<ui::Switch>("Monitor", true);
monitor.setChecked(false);
auto connection = monitor.events.subscribe<ui::CheckedChanged>(
  [](const ui::CheckedChanged& event) { /* use event.checked */ });
```

## Declarative C++ and LBX

`Switch("Monitor").bindChecked(monitor).onChange(changed)` accepts
a `State<bool>` and a typed callback.

```cpp
inline auto MonitorField(State<bool> monitor) {
  return <Switch bind:checked={monitor}
    onChange={[monitor](const ladybyte::ui::CheckedChanged& event) {
      monitor.set(event.checked);
    }}>Monitor</Switch>;
}
```

## Behavior and constraints

Pointer release over the switch, Space or Enter toggles the boolean.
Programmatic `setChecked` is silent. The switch is a binary control,
not a slider. Numeric ranges and intermediate values are not supported.

Web uses a button with switch role and aria-checked, with a default
sliding-thumb presentation and browser keyboard focus.

UIKit uses a real UISwitch with an optional adjacent caption; the switch itself is the touch and accessibility control. UIKit valueChanged invokes the shared C++ activation; silent setChecked projects with [setOn:animated:](https://developer.apple.com/documentation/uikit/uiswitch/seton(_:animated:))
without emitting a new event. Caption, ID and enabled ancestry are mapped to the native control. UIKit supports [basic CSS](Styles.md#uikit-css-foundation); hardware keyboard traversal and device/VoiceOver verification remain pending.

AppKit uses a native NSSwitch with a label; the C++ state model remains the source of truth. Apple runtime validation is pending.
