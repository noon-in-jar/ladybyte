# SpinBox

[SpinBox](api:ui::SpinBox) is a cross-platform numeric stepper with decrement and
increment buttons. It uses the same range model as [Slider](Slider.md).
Available in SDL native, Web, UIKit and AppKit through the same C++ and LBX APIs.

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

Arrow Up/Down and the minus/plus controls step relative to the current
value. Home/End select limits. A finite decimal commits on Enter and
clamps to the range, including values that do not fall on a step grid.
Escape and focus loss discard an uncommitted draft. Programmatic setters
clamp silently; only a changed committed value emits ValueChanged.
Use `:in-range` or `:out-of-range` in a stylesheet for live feedback on a
finite decimal draft without committing it. An incomplete or malformed draft
matches neither. A changed bound reclassifies the draft; a changed committed
value restores the numeric display. See [Numeric range selectors](Styles.md#numeric-range-selectors).


Native uses a custom-drawn stepper and a simple append/backspace draft.
Web uses an accessible spinbutton text field with two HTML buttons and
normal browser text editing (including selection and clipboard). When a
Web draft is being edited, Left/Right and Home/End move the caret;
otherwise they step or select limits. Browser text editing does not
commit until Enter. Invalid decimal drafts are discarded.

UIKit uses a UITextField and native minus/plus buttons. Its locale-independent
decimal grammar and relative steps follow the shared model; Return commits,
focus loss and Escape discard drafts, and programmatic setters are silent.
The keyboard requests numbers and punctuation to permit minus and Return.
Hardware Up/Down request steps, Home/End request bounds when no draft
is present, and Left/Right keep native caret movement. Display uses the SDL precision (12 significant digits); the exact
double is retained until a different valid draft is committed. A device
language's decimal separator is not translated in this slice. UIKit supports
basic CSS; hardware keys, keyboard behavior and accessibility need device verification.

AppKit uses an editable NSTextField and a native NSStepper. The stepper
requests one relative step per click; the portable C++ model, not the native
direction control, owns the exact double, bounds and step. Return commits,
Escape and focus loss discard drafts, and programmatic setters are silent.
Unmodified Up/Down step; Home/End request bounds when the text is unchanged.
Text selection, clipboard shortcuts and composition use the AppKit field
editor. The native stepper reports the model value to accessibility and
routes accessibility increment/decrement through the same model.

The number field supports basic CSS font and text color, while padding,
size and authored outer borders use the common AppKit projection. The
stepper keeps the system material. Actual macOS keyboard, IME, stepper and
VoiceOver behavior still need native SDK and runtime verification.
