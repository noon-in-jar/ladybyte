# Select

[Select](api:ui::Select) is a single-choice dropdown. It inherits
the [ComboBox](ComboBox.md) API, but uses the `select` native CSS selector
rather than `combobox`. SDL native, Web, UIKit and AppKit are supported.

## Imperative C++

```cpp
auto& mode = panel.createElement<ui::Select>();
mode.setItems({"Mono", "Stereo"});
mode.setSelectedIndex(1);
auto connection = mode.events.subscribe<ui::SelectionChanged>(
  [](const ui::SelectionChanged& event) { /* use event.index */ });
```

## Declarative C++ and LBX

`Select().items({"Mono", "Stereo"}).bindSelectedIndex(mode).onChange(changed)`
uses a `State<int>` storing the zero-based selected index.

```cpp
inline auto OutputMode(State<int> mode) {
  return <Select items={std::vector<std::string>{"Mono", "Stereo"}}
    bind:selectedIndex={mode}
    onChange={[mode](const ladybyte::ui::SelectionChanged& event) {
      mode.set(event.index);
    }} />;
}
```

## Behavior and constraints

-1 means no selection; out-of-range indices throw. Replacing the list
preserves the selection when possible. Setters are silent. User
selection publishes SelectionChanged containing the index.
The popup, keyboard navigation and ownership rules are identical to
ComboBox. This is a fixed list, not a multi-select or searchable picker.

The dropdown overlays other UI rather than pushing it down.
Web uses a browser-managed HTML select picker, with a different
Ladybyte CSS type selector from ComboBox. See [ComboBox](ComboBox.md)
for popup placement and the limits of the Web open-state query.

SDL native and UIKit Select use the same anchored popup and bounded visible-row recycling as [ComboBox](ComboBox.md#large-lists-on-native-platforms). UIKit uses system styling and a reused native table; basic CSS is supported on the closed control, and actual device validation remains pending.


## AppKit

The macOS AppKit adapter uses a native transient NSPopover anchored to the
closed button. Its fixed-height NSTableView shows at most eight rows, obtains
labels on demand from the shared selection projection and reuses row views.
Opening the picker overlays the other controls, never changes their layout.
Click a row or use keyboard navigation and Return to commit; Escape or an
outside click cancels. Selecting and replacing options programmatically remain
silent. Actual macOS focus, cell reuse and visual behavior require device testing.

## Structured choices

Use `Option` for a display label with an optional distinct submitted value,
and `Optgroup` for a labelled group. Both can be disabled. These are contextual
value descriptions, not child widgets; the existing selection control still
owns the picker and its bounded row cache.

```cpp
auto& language = panel.createElement<ui::Select>();
language.setOptions({
  ui::Option("German").value("de"),
  ui::Optgroup({ui::Option("French").value("fr"),
                ui::Option("Japanese").value("ja")}).label("Available"),
  ui::Optgroup({ui::Option("Spanish").value("es")}).label("Unavailable").disabled()
});
language.setSelectedIndex(1);
auto submitted = language.selectedValue(); // optional<string> containing "fr"
```

```cpp
return <Select selectedIndex={0}>
  <Option value="de">German</Option>
  <Optgroup label="Available">
    <Option value="fr">French</Option>
    <Option value="ja">日本語</Option>
  </Optgroup>
  <Optgroup label="Unavailable" disabled>
    <Option value="es">Spanish</Option>
  </Optgroup>
</Select>;
```

The same children work in declarative C++ (`Select(Option("German").value("de"), ...)`)
and `ComboBox`. Existing `items` and `setItems` continue to accept plain strings.
Use only one source of choices per control. Group headings do not consume indices;
disabled options remain in the index sequence but cannot be chosen by the user.
Programmatic assignment remains silent and can select a disabled option.
Without an explicit value, the option label is its submitted value.
`selectedValue()` returns no value for an empty selection.

Web projects real HTML `option` and `optgroup` nodes. Native pickers use
nonselectable group headings and disabled rows in their existing recycled list.
Native group appearance is platform-specific; per-option CSS, multiple selection,
and native device validation of the Apple adapters are not covered here.
