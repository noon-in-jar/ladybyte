# Slider

[Slider](api:ui::Slider) is a horizontal numeric input. Available in
SDL native, Web and UIKit UI. It shares the range model with [ProgressBar](ProgressBar.md).

## Imperative C++

```cpp
auto& slider = panel.createElement<ui::Slider>();
slider.setRange(0, 100, 5);
slider.setValue(40);
auto connection = slider.events.subscribe<ui::ValueChanged>(
  [](const ui::ValueChanged& event) { /* use event.value */ });
```

## Declarative C++ and LBX

`Slider().range({0, 100, 5}).bindValue(volume).onChange(changed)`
describes the same control. Numeric binding is one-way; write back to the
state from the callback.

```cpp
inline auto VolumeSlider(State<double> volume) {
  return <Slider range={ladybyte::ui::Range{0, 100, 5}}
    bind:value={volume} css="width:200px"
    onChange={[volume](const ladybyte::ui::ValueChanged& event) {
      volume.set(event.value);
    }} />;
}
```

## Behavior and constraints

Native pointer tracking is continuous; keyboard arrows step and Home/End
select the bounds. Web uses HTML range input and snaps visual/user values
to the step grid. UIKit uses a normalized UISlider track and maps user
input onto the same portable step grid. Programmatic `setValue` clamps without quantizing or
emitting events. Bounds must increase with finite span, and step must be
finite and positive. Web and UIKit additionally have `onInput` for continuous input
when both `onInput` and `onChange` are supplied (change then commits).
See [browser applications](../application/Web.md) for accessibility and
browser event details. UIKit sends input while dragging and commits on
touch release, without a duplicate change callback when only onChange
is supplied. Programmatic changes preserve the exact double value in
C++; UIKit projects it to a float fraction. A non-aligned maximum may
be reached programmatically but not as a stepped user value. UIKit supports basic CSS;
actual touch tracking, hardware keyboard and VoiceOver still need device
validation. See [UISlider](https://developer.apple.com/documentation/uikit/uislider).

AppKit uses NSSlider with a normalized track, common step snapping and pointer input/commit events. Native track appearance is retained unless CSS explicitly supplies a supported foreground tint. Apple runtime validation is pending.
