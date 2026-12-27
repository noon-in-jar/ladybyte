# Dialog

The shared Dialog API runs on SDL, Web, UIKit and AppKit. Focus and presentation capabilities differ by backend as described below.

A [Dialog](api:ui::Dialog) inherits all [Popup](Popup.md) options. It
starts closed, centered and nonmodal. Focus entry and Escape are enabled.
Outside dismissal is off. No native window is created.

```cpp
auto& dialog = panel.createElement<ui::Dialog>();
dialog.setModal(true);
auto& accept = dialog.createElement<ui::Button>("Save");
auto click = accept.clicked.subscribe<ui::Clicked>(
  [&](const auto&) { dialog.finish(1); });
dialog.setOpen(true);
```

`setModal(true)` dims lower layers, blocks background pointer input and
shortcuts and traps focus. Nested popups remain usable. Use `modal()`
to inspect the policy. `finish(int)` closes an open dialog with a result.
Read `result()` in the Closed handler. Ordinary dismissal leaves the
optional empty. The next opening clears the previous result.

```cpp
<Dialog bind:open={showInspector} modal={false}>
  <Label>Inspector</Label>
</Dialog>
```

The same Dialog API is available on portable backends. Web projects a real
`dialog` element, using `showModal()` for modal focus and background input
blocking, and `show()` for nonmodal presentation. Native Apple uses host
overlay views; native keyboard/focus behavior is bounded by the platform
adapter rather than a full SDL focus-scope port. `finish(int)` and
`result()` remain C++ state, with dismissal reasons shared with Popup.
