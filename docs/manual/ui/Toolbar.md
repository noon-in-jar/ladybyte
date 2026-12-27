# Toolbar

Horizontal [Panel](Panel.md) with six units between children and a distinct toolbar theme. Add controls in display order.
Use a [MenuBar](MenuBar.md) for drop-down commands and keyboard shortcuts.

## Example

```cpp
ui::Panel root;
auto& bar = root.createElement<ui::Toolbar>();
bar.setCss("padding:10px 6px");
bar.createElement<ui::Button>("File");
bar.createElement<ui::Label>("Ready");
```

## Declarative C++ and LBX

`Toolbar(Button("File"), Label("Ready")).css("padding:8px")`
builds a horizontal row. Available on SDL native, Web and UIKit.

```cpp
inline auto FileToolbar(std::function<void()> open) {
  return <Toolbar css="padding:8px;gap:6px">
    <Button onClick={open}>File</Button>
    <Label>Ready</Label>
  </Toolbar>;
}
```

## Behavior and constraints

Orientation and default spacing are set by construction. Override the gap with CSS on SDL native, Web and UIKit, or use a horizontal imperative Panel. UIKit projects the toolbar as a horizontal UIStackView with the shared six-point default spacing and a system background. Its children retain the same ownership, ordering and events; UIKit supports [basic CSS](Styles.md#uikit-css-foundation); Xcode/device layout validation remains pending. See the [desktop recipe](../../cookbook/Desktop.md) for click wiring.


AppKit projects a horizontal NSStackView; this is a local UI toolbar, not an NSToolbar attached to the title bar. Its native push buttons use the system Glass bezel on supported macOS 26+ SDK/OS, unless authored CSS replaces it. Apple runtime validation is pending.

[API Reference · ui::Toolbar](api:ui::Toolbar)
