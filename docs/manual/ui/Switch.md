# Switch

[Switch](api:ui::Switch) presents a native binary choice as a sliding
thumb. It uses the same boolean value and events as [CheckBox](CheckBox.md).
Not yet available on Web.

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
