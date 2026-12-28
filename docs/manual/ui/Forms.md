# Forms

[Form](api:ui::Form) groups the existing imperative UI controls into an application-local
form. It projects to a real HTML form on Web and a retained native container on SDL,
UIKit and AppKit. `Fieldset` groups related inputs, `Legend` provides the first child's
caption, and `Output` displays text such as a calculated result. Reuse
[Label](Label.md) with `setLabelFor` to focus or activate the control having the
corresponding unique ID. [Meter](api:ui::Meter) is a passive bounded measurement,
distinct from [ProgressBar](ProgressBar.md); range and value are finite and clamped
by the same numeric model.

```cpp
auto& form = context.createElement<ui::Form>();
auto& fields = form.createElement<ui::Fieldset>();
fields.createElement<ui::Legend>("Account");
auto& caption = fields.createElement<ui::Label>("Username");
caption.setLabelFor("username");
auto& input = fields.createElement<ui::TextInput>();
input.setId("username");
input.setFormName("username");
auto& submit = form.createElement<ui::Button>("Save");
submit.setRole(ui::ButtonRole::Submit);
auto connection = form.events.subscribe<ui::FormSubmitted>(
  [](const ui::FormSubmitted& event) { /* consume event.fields */ });
```

The same controls and event contract work in LBX. Existing text and checked bindings
continue to own application state.

```cpp
return <Form on:FormSubmitted={save} on:FormReset={restoreDefaults}>
  <Fieldset>
    <Legend>Account</Legend>
    <Label for="username">Username</Label>
    <TextInput id="username" name="username" bind:value={username}/>
    <Output bind:text={username}/>
  </Fieldset>
  <Meter range={ladybyte::ui::Range{0,100,1}} value={42.0}/>
  <Button role={ladybyte::ui::ButtonRole::Submit}>Save</Button>
  <Button role={ladybyte::ui::ButtonRole::Reset}>Reset</Button>
</Form>;
```

An explicit submit button or submission by Enter produces an ordered snapshot of
named enabled controls, including repeated names. Unchecked toggles and unselected or disabled choices are omitted.
Choices submit their explicit option value, falling back to the display label. Typed dates
submit ISO civil dates (YYYY-MM-DD), and typed colors submit lowercase RGB hex, with
alpha appended when non-opaque. Slider and SpinBox values submit locale-independent
decimal strings that round-trip to the original numeric value, including on iOS 15.
Programmatic `form.submit()` uses the same contract; invalid
fields emit `FormInvalid` instead. Reset emits `FormReset`; the application restores
its states, so bindings and native controls cannot diverge. There is no implicit
network request, browser navigation or automatic DOM reset. Submission also
marks every enabled, editable TextInput/TextArea as having interacted for
CSS `:user-valid` and `:user-invalid`, including fields after the first
invalid one. Reset clears that interaction state before emitting
`FormReset`; neither operation evaluates extra custom predicates or
changes the binding-owned values. See [Validity selectors](Styles.md#validity-selectors).
Ordinary Button retains
its action-only default. Nested forms are invalid, Legend is first in its Fieldset,
and disabling a fieldset disables its descendant interactive controls. Legend is
text-only, not an interactive child container.

Meter currently supports finite min/max/value via the common Range model; HTML
low/high/optimum coloring thresholds are not yet exposed. Native labels request
focus on associated controls; toggle and button activation follows the existing
shared events. Apply CSS for fieldset border/spacing and meter appearance.
