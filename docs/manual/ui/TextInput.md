# TextInput

[TextInput](api:ui::TextInput) edits one line. On SDL native, the
[Editor](api:text::Editor) stores committed UTF-8; Web and UIKit use the
shared portable text-control model with their platform editor. Selection offsets
are byte indices snapped backwards to grapheme boundaries.
[TextArea](TextArea.md) uses the same model.

```cpp
auto& name = panel.createElement<ui::TextInput>();
name.setPlaceholder("Username");
name.setMaxLength(30);
name.setValidator([](std::string_view next) { return !next.contains('/'); });
name.setValue("Ada");
name.select(0, name.value().size());
```

With the declarative namespace in scope, use
`TextInput().bindValue(username).onChange(changed)` or LBX.

```cpp
<TextInput bind:value={username} placeholder="Username"
  onChange={changed} onSubmit={submitted} css="placeholder-color:#667788" />
```

Omit the binding for local editing. A string assignment is silent; SDL
native resets its history when the value changes. A two-way `State<std::string>` binding
receives committed edits. The typed events are `ui::TextChanged` and
`ui::Submitted`, each carrying a value. Limits count graphemes and
validators inspect the proposed user edit. Programmatic assignments
bypass these checks. Password display masks text and restricts standard copy/cut actions.
The underlying text and undo history remain in memory.

SDL native, Web, UIKit and AppKit support the same string binding, value, placeholder,
read-only, validator and maximum length APIs. Native editing behavior
below uses Ladybyte's text engine; Web uses the browser's input control,
including its own selection and undo behavior. UIKit uses UITextField
and the shared C++ validation model. See
[browser applications](../application/Web.md) for platform differences.

On SDL native, use Shift to extend selection, Ctrl or Meta for word movement and
A/C/X/V/Z/Y shortcuts, and Enter to submit. Read-only fields permit
selection and copy. Disabled fields cannot receive focus. The editor
scrolls a focused caret into view. The window host supplies clipboard
callbacks, committed text and IME preedit. Application windows schedule
blinks every 500 ms. A standalone context needs host callbacks for
clipboard and blinking. Native candidate placement and selection inside
the preedit are not currently exposed.


## Typed fields and validation

Use the existing editor rather than a new widget class for search, email, URL,
telephone and ISO date/time-like values.

```cpp
auto& email = panel.createElement<ui::TextInput>();
email.setInputKind(ui::InputKind::Email);
email.setRequired(true);
email.setValue("learner@example.org");
bool valid = email.checkValidity();
```

```cpp
<TextInput inputKind={ladybyte::ui::InputKind::Search} bind:value={query}/>
<TextInput inputKind={ladybyte::ui::InputKind::Date} required value="2024-02-29"/>
<TextInput inputKind={ladybyte::ui::InputKind::LocalDateTime} bind:value={appointment}/>
```

Supported kinds: `Text`, `Search`, `Email`, `Url`, `Telephone`,
`Date`, `Time`, `Month`, `Week` and `LocalDateTime`.
`validInputValue(kind, value, required)` performs renderer-independent
syntax checking; a field's `checkValidity()` also checks its custom
validator and grapheme limit. A required field must be nonempty.
The CSS `:valid` and `:invalid` selectors reflect these committed constraints
while the field is enabled and editable. With a custom validator, call
`checkValidity()` after silent programmatic assignment (or external predicate
state changes) to refresh the CSS snapshot; accepted user edits already do so.
Use `:user-invalid` or `:user-valid` to delay feedback until a committed
edit or submission attempt. `setValidationInteracted(false)` clears that
interaction flag without altering the value; a containing Form reset does
the same. See [Validity selectors](Styles.md#validity-selectors).

Email checks syntax, not deliverability; URL checks absolute URI syntax,
not a network or safe-navigation check. Telephone accepts unrestricted text.

Temporal kinds require years 0001–9999, Gregorian dates (`YYYY-MM-DD`),
ISO week numbers (`YYYY-Www`), months (`YYYY-MM`), minute precision time
(`HH:mm`) and local date/time (`YYYY-MM-DDTHH:mm`). Nonempty programmatic
temporal values must match the syntax; invalid assignment throws without
changing the prior value. Clear an incompatible value before switching kind.
Password masking remains a plain text editor feature.

SDL and AppKit retain incomplete ISO drafts; UIKit uses native keyboard
hints and a search clear button. Web uses actual HTML input types;
partial editing, picker presentation and selection capability depend
on the browser. Selection is a no-op on HTML input types without a
Selection API. Enter submission checks required and syntax constraints;
`checkValidity()` checks all constraints for form validation.

Use [DatePicker](DatePicker.md) and [ColorPicker](ColorPicker.md) for
typed nonempty dates and RGBA colors. File input is not implemented here;
a future chooser must grant explicitly selected file capabilities, not
unrestricted local paths, including on Web and sandboxed mobile platforms.

## UIKit

On iOS the native UITextField manages keyboard input, secure entry,
selection and undo. The C++ model owns the committed value, validates
user edits after marked IME composition, and silently restores the
previous value and selection on rejection. Return submits without
changing the value. Read-only fields permit native selection while
blocking edits; disabled or hidden fields resign first responder.
The native selection range is ordered (backwards selection direction
is not exposed). Placeholder text, identifiers and enabled ancestry
are projected to the editor. UIKit uses its own secure-entry display
and blocks standard copy/cut for password fields.

UIKit supports [basic CSS](Styles.md#uikit-css-foundation), including editor placeholder color. Actual Xcode builds, keyboard/IME behavior,
hardware keyboard, secure entry, selection and VoiceOver need device
or simulator verification. See [UITextFieldDelegate](https://developer.apple.com/documentation/uikit/uitextfielddelegate)
and [marked text](https://developer.apple.com/documentation/uikit/uitextinput/markedtextrange).


## AppKit

Native NSTextField and NSSecureTextField provide editing, selection, system
keyboard focus and composition. The shared portable model validates committed
UTF-8, grapheme length, read-only state and user-change events; ordinary
programmatic assignments are silent. TextInput uses the native single-line
editor and Return submits without inserting a newline. CSS foreground, font
and placeholder colors are projected separately from native field styling.
Actual macOS IME, secure field, undo and selection behavior require testing.


## Automatic writing direction

By default text direction follows the first strong directional character in
each paragraph, independent of the application's layout locale. An explicit
widget direction or author CSS overrides automatic direction. See
[reading direction](Context.md#reading-direction) for platform behavior,
neutral text and limitations.

## Datalist suggestions

A `Datalist` is a contextual list of optional suggestions, not a second
editor. The current text can be any valid value, even if it is absent from
the list. On Web a real HTML `datalist` is associated with its field; on
native, the field has a suggestion picker and retains its normal editor.
The native picker opens from its arrow or Down and reuses bounded list rows.
Choosing a suggestion replaces the field value and goes through the same
length and validator checks as typed edits. A successful changed value
publishes `TextChanged`; disabled suggestions cannot be chosen.

```cpp
auto& city = panel.createElement<ui::TextInput>();
city.setSuggestions(ui::Datalist({
  ui::Option("Berlin"), ui::Option("Paris"), ui::Option("東京")
}));
```

```cpp
return <TextInput placeholder="Choose or type a city">
  <Datalist>
    <Option value="Berlin"/>
    <Option value="Paris"/>
    <Option value="東京"/>
  </Datalist>
</TextInput>;
```

Declarative C++ also supports `TextInput(Datalist(Option("Berlin"), Option("Paris")))`.
Use `setSuggestions(ui::Datalist{})` to remove suggestions. They are inactive
for read-only, disabled or password fields; multiline TextArea is not supported.
The browser manages filtering and suggestion presentation; native pickers
currently offer the supplied enabled options without requiring a match to the
typed prefix. UIKit/AppKit runtime and keyboard behavior require Apple testing.
