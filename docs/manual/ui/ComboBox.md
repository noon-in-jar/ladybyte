# ComboBox

[ComboBox](api:ui::ComboBox) is a single-choice dropdown over owned
string labels. It is not an editable text field. [Select](Select.md) has
the same behavior with a separate CSS selector. SDL native, Web, UIKit and AppKit are supported.

## Imperative C++

```cpp
auto& input = panel.createElement<ui::ComboBox>();
input.setItems({"Mic", "Line"});
input.setSelectedIndex(0);
auto connection = input.events.subscribe<ui::SelectionChanged>(
  [](const ui::SelectionChanged& event) { /* use event.index */ });
```

## Declarative C++ and LBX

Use `ComboBox().items({"Mic", "Line"}).bindSelectedIndex(index).onChange(changed)`.

```cpp
inline auto AudioInput(State<int> index) {
  return <ComboBox items={std::vector<std::string>{"Mic", "Line"}}
    bind:selectedIndex={index}
    onChange={[index](const ladybyte::ui::SelectionChanged& event) {
      index.set(event.index);
    }} />;
}
```

## Behavior and constraints

The selection initially equals -1 (none). Setting -1 clears it; any other
invalid index throws `std::out_of_range`. Changing items preserves a valid
index. Setters are silent. On native, open using pointer or Space/Enter; Up/Down,
Home/End or the wheel highlight an option, and Enter or click commits.
Escape or focus loss cancels. The popup draws at most eight rows inside
the current context and requires room for one full row. See
[form controls](Controls.md) for the shared selection behavior.

## Popup and platform behavior

Opening the dropdown overlays neighboring UI: the option list is not a
normal layout child, and controls below it keep their positions. The
native renderer uses its existing context popup, which may open above
instead of below when available space is limited. Web uses the browser's
native HTML select picker. Browser popup appearance, preview/commit
keyboard behavior and positioning are platform-controlled. UIKit uses
a UIButton anchored to a native UITableView overlay attached to the
scene, outside the application panel layout. It fits at most eight
whole rows above or below the field in the host safe area, preferring
below when both sides fit equally well. No complete row means no popup.

`isOpen()` reports the SDL or UIKit popup's attached state and is a
best-effort query using the browser's `:open` selector on Web (false
when unsupported). UIKit closes before a committed selection callback,
on outside tap or Escape, item replacement, hiding, disabling, removal,
or scene deactivation. Scrolling alone never commits. Hardware Up/Down,
Home/End, Enter/Space and Escape are wired on the overlay; actual iOS
hardware focus, keyboard, touch and VoiceOver behavior need validation.

Item labels must be well-formed UTF-8 without embedded NULs. Web builds
plain text options, not HTML markup. Programmatic changes preserve a
still-valid index, otherwise clear it to -1; they never emit a change.

### Large lists on native platforms

ComboBox and Select retain their logical item strings and selection, but recycle
text layouts for the visible popup rows (up to eight), plus the selected label.
The initial exact intrinsic size still measures every label; that size is cached
until the items, font, or font map change. Scrolling and jumping do not rescan the
list, and the popup remains an overlay. Web continues to use the browser's
native HTML select picker.


UIKit keeps the projected item strings and a selected label; it does not
allocate a native row or shape text for all entries. The fixed-height
[UITableView cell reuse queue](https://developer.apple.com/documentation/uikit/uitableview/dequeuereusablecell(withidentifier:for:))
provides the visible rows and its own small reuse pool. Only the closed
selected label and displayed cells are converted to native strings.
The picker width follows the anchor (at least a preferred 160 points,
limited by the safe area); long labels truncate visually and retain their
full accessibility label. Programmatic selection refreshes visible cells
without rebuilding options, and replacement dismisses the old picker.
UIKit supports [basic CSS](Styles.md#uikit-css-foundation) on the closed control; popup rows use system typography. The portable tests exercise a 25,000-item
projection and geometry, but actual native cell allocation, scrolling,
focus and accessibility require simulator or device testing.


## AppKit

The macOS AppKit adapter uses a native transient NSPopover anchored to the
closed button. Its fixed-height NSTableView shows at most eight rows, obtains
labels on demand from the shared selection projection and reuses row views.
Opening the picker overlays the other controls, never changes their layout.
Click a row or use keyboard navigation and Return to commit; Escape or an
outside click cancels. Selecting and replacing options programmatically remain
silent. Actual macOS focus, cell reuse and visual behavior require device testing.
