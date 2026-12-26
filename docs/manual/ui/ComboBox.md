# ComboBox

[ComboBox](api:ui::ComboBox) is a native single-choice dropdown over owned
string labels. It is not an editable text field. [Select](Select.md) has
the same behavior with a separate CSS selector. Neither supports Web yet.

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
index. Setters are silent. Open using pointer or Space/Enter; Up/Down,
Home/End or the wheel highlight an option, and Enter or click commits.
Escape or focus loss cancels. The popup draws at most eight rows inside
the current context and requires room for one full row. See
[form controls](Controls.md) for the shared selection behavior.
