# TextInput

[TextInput](api:ui::TextInput) edits one line. The shared
[Editor](api:text::Editor) stores committed UTF-8. Selection offsets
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

Omit the binding for local editing. A string assignment is silent and
resets history when different. A two-way `State<std::string>` binding
receives committed edits. The typed events are `ui::TextChanged` and
`ui::Submitted`, each carrying a value. Limits count graphemes and
validators inspect the proposed user edit. Programmatic assignments
bypass these checks. Password display masks each grapheme and prevents
clipboard export. The underlying text and undo history remain in memory.

Native and Web support the same string binding, value, placeholder,
read-only, validator and maximum length APIs. Native editing behavior
below uses Ladybyte's text engine; Web uses the browser's input control,
including its own selection and undo behavior. See
[browser applications](../application/Web.md) for platform differences.

Use Shift to extend selection, Ctrl or Meta for word movement and
A/C/X/V/Z/Y shortcuts, and Enter to submit. Read-only fields permit
selection and copy. Disabled fields cannot receive focus. The editor
scrolls a focused caret into view. The window host supplies clipboard
callbacks, committed text and IME preedit. Application windows schedule
blinks every 500 ms. A standalone context needs host callbacks for
clipboard and blinking. Native candidate placement and selection inside
the preedit are not currently exposed.
