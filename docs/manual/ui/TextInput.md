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
