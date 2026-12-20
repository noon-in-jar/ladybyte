# Popup

[Popup](api:ui::Popup) is a [Portal](Portal.md) that starts closed.
Its children remain mounted across close and reopen. It does not trap
focus. By default an outside press or Escape closes the top popup.
The dismissing press is consumed.

```cpp
auto& popup = panel.createElement<ui::Popup>();
popup.setAnchorRect({20, 40, 100, 25});
popup.createElement<ui::Button>("Select");
popup.setOpen(true);
```

Use `Popup(Button("Select")).bindOpen(opened)` or LBX with a boolean state.

```cpp
<Popup bind:open={opened} anchor={anchorRef} placement={Placement::Bottom}
       dismissOnOutsideClick dismissOnEscape focusOnOpen>
  <Button onClick={choose}>Select</Button>
</Popup>
```

Use setOpen for imperative visibility. The onOpen and onClose callbacks
receive Opened and Closed events. Set focusOnOpen to enter the scope on
opening. A dismissed scope can restore the previous eligible focus.
Apply ordinary panel styling and give the popup explicit CSS dimensions
when intrinsic sizing is unsuitable.
