# Portal

A [Portal](api:ui::Portal) is a focus scope owned by its logical panel.
The context presents it in the in-window overlay layer. The logical
parent owns the lifetime and remains the event and focus ancestor.
The parent skips its space during measurement and arrangement.
The context measures it against the viewport after ordinary layout.
Nested layers paint after their owners. Hit testing checks the layers in
reverse order. The logical parent's clip does not clip the portal.

```cpp
auto& floating = panel.createElement<ui::Portal>();
floating.setAnchorRect({80, 60, 0, 0});
floating.createElement<ui::Label>("Floating content");
```

With the declarative namespace in scope, use
`Portal(Label("Floating content")).anchorRect({80, 60, 0, 0})` or LBX.

```cpp
<Portal anchor={buttonRef} placement={Placement::Right}>
  <Label>Floating content</Label>
</Portal>
```

Absolute placement uses the anchor origin. Center uses the viewport.
Bottom, Top, Left and Right prefer the selected edge and flip when the
other side has more room and the preferred side overflows. The result
is clamped to the viewport. The anchor resolver must return a live
element in this context or null. Use an ElementRef in declarative code.
Call globalToLocal and localToGlobal with context and panel coordinates.

Styles use the standard panel selectors, classes and IDs. There is one
context overlay destination. Named presentation targets and CSS inheritance
across ancestors are unavailable. Use [Popup](Popup.md) for dismissal.
