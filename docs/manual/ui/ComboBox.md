# ComboBox

[ComboBox](api:ui::ComboBox) is a single-choice dropdown over owned
string labels. It is not an editable text field. [Select](Select.md) has
the same behavior with a separate CSS selector. Both native and Web are supported.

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
keyboard behavior and positioning are platform-controlled.
`isOpen()` is exact for native popups and a best-effort query using the
browser's `:open` selector on Web (false when unsupported).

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
