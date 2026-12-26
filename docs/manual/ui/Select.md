# Select

[Select](api:ui::Select) is a single-choice dropdown. It inherits
the [ComboBox](ComboBox.md) API, but uses the `select` native CSS selector
rather than `combobox`. Both native and Web are supported.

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

Native Select uses the same bounded visible-row recycling as [ComboBox](ComboBox.md#large-lists-on-native-platforms).
