# TextArea

[TextArea](api:ui::TextArea) extends [TextInput](TextInput.md) with
multiline navigation, editing and scrolling. Set a finite width for wrapping
and a finite height for vertical scrolling.

```cpp
auto& notes = panel.createElement<ui::TextArea>();
notes.setWrap(true);
notes.setAcceptTab(true);
notes.setCss("width:300px;height:120px;padding:6px");
```

The declarative builder accepts `TextArea().wrap(true).bindValue(notes)`.
In LBX, use a shared string state.

```cpp
<TextArea bind:value={notes} placeholder="Notes" wrap acceptTab />
```

Available in SDL native, Web, UIKit and AppKit. Portable multiline text normalizes
line endings to LF and does not support password masking. The following
native editing details describe Ladybyte's own editor; browser and UIKit
selection, undo and navigation follow the platform editor.

On SDL native, wrapping defaults off. Tab navigates unless acceptTab is set. Shift+Tab
retains backwards traversal. Enter inserts a line break unless acceptEnter
is false. Ctrl+Enter submits. Home and End use the visual line and the
command modifier moves to document boundaries. Selection can span lines.
Undo keeps up to 100 complete edits. Full-buffer layout and snapshot
history are intended for form fields and modest documents.


## UIKit

The iOS adapter uses UITextView with a placeholder label, native
scrolling, the same committed UTF-8 validation as TextInput, and a
default minimum preferred area. The wrap option sets the native text
container width. Return submits when acceptEnter is false; otherwise
it inserts a newline. With a hardware keyboard, acceptTab requests
insertion of Tab, and Ctrl/Command+Return requests submission.
Read-only mode uses native selectable, noneditable text. UIKit supports [basic CSS](Styles.md#uikit-css-foundation) but does not
provide the SDL focus manager, and does not expose
portable undo history or selection direction. Keyboard avoidance,
hardware shortcuts, IME, no-wrap scrolling and accessibility must
be tested on a real iOS device or simulator.


## AppKit

The multiline projection is an NSTextView inside a native scrolling
NSScrollView. It uses the same committed value and validator as TextInput.
The native editor supports wrap/no-wrap, selection, placeholder, read-only,
Tab acceptance and Return submission. Password masking is not supported
for multiline portable editors. User edits and native text composition need
macOS runtime verification.


## Automatic writing direction

By default text direction follows the first strong directional character in
each paragraph, independent of the application's layout locale. An explicit
widget direction or author CSS overrides automatic direction. See
[reading direction](Context.md#reading-direction) for platform behavior,
neutral text and limitations.
