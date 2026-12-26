# SpinBox

[SpinBox](api:ui::SpinBox) is a native numeric stepper with decrement and
increment buttons. It uses the same range model as [Slider](Slider.md).
Not yet available on Web.

## Imperative C++

```cpp
auto& quantity = panel.createElement<ui::SpinBox>();
quantity.setRange(1, 20, 1);
quantity.setValue(2);
auto connection = quantity.events.subscribe<ui::ValueChanged>(
  [](const ui::ValueChanged& event) { /* use event.value */ });
```

## Declarative C++ and LBX

`SpinBox().range({1, 20, 1}).bindValue(quantity).onChange(changed)`
binds the numeric state. The callback must update it explicitly.

```cpp
inline auto QuantityField(State<double> quantity) {
  return <SpinBox range={ladybyte::ui::Range{1, 20, 1}}
    bind:value={quantity} css="width:120px"
    onChange={[quantity](const ladybyte::ui::ValueChanged& event) {
      quantity.set(event.value);
    }} />;
}
```

## Behavior and constraints

Arrow keys step; Home/End select limits. Type digits, an optional leading
minus and a decimal point while focused. Enter commits a valid draft;
Backspace removes the last character. Escape, pointer down or focus loss
discards it. There is no clipboard, IME or cursor-based editing in the
numeric draft. Programmatic setters clamp and do not emit ValueChanged.
