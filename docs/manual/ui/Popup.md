# Popup

The retained open/close API is shared by SDL, Web, UIKit and AppKit. SDL also supports the advanced focus-scope and Canvas presentation options described below.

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

## Policies and lifetime

Popup defaults to Bottom placement and inherits [Portal](Portal.md)
options. Use `open` or `bind:open` in LBX, `.open(bool)` or
`.bindOpen(state)` in C++. Both `setVisible` and `setOpen` change the
logical state returned by `isOpen()`. With `focusOnOpen` enabled the
popup enters the scope on opening. Use `trap` to restrict keyboard
focus, `restoreFocus` to control restoration (on by default) and
[Dialog](Dialog.md) for modal blocking.

`dismissOnOutsideClick` and `dismissOnEscape` default to true. A press
outside a nested popup normally dismisses only that popup. Enable
`forwardOutsidePress` to hit-test again after nonmodal dismissal.
The new target may receive the press. Forwarding stops after one retry
and respects any newly opened modal. Keep this option off for destructive
actions. A pointer pass-through popup skips outside dismissal.

Call `dismiss(ui::DismissReason::Selection)` for a completed selection.
Read `Closed::reason` for Programmatic, Selection, OutsidePress, Escape,
AnchorRemoved, ParentClosed or Detached. Hiding an owner closes nested
popups. Removal disconnects managed subscriptions and releases references.
Request removal outside synchronous dispatch. Context destruction releases
the tree without sending final callbacks to potentially expired clients.

## Transition hooks (SDL only)

```cpp
popup.setDeferExit(true);
popup.setPresentation([](const ui::Portal& layer, graphics::Canvas& canvas) {
  canvas.translate({0, 4});
  layer.paint(canvas);
});
popup.setOpen(false);
// When your transition completes, while the popup is still mounted
if (popup.exiting()) popup.finishExit();
```

Opening and closing are immediate by default. With `deferExit`, closing
disables input and fires Closed while the last arranged content can
still paint. Reopening cancels the exit. Cancel stale completion callbacks
in your driver. Detachment, parent closure and anchor loss discard the
presentation. The `presentation` callback runs inside saved canvas state.
Use canvas transforms for translation and scale, or supply custom drawing
for opacity. Call `invalidatePaint()` on frame changes. Hit testing uses
untransformed bounds. Ladybyte supplies no overlay clock or group fade.

## Cross-platform popup projection

`Popover` is an alias of Popup, not a second control. It has the same
`setOpen`, dismissal reasons, retained subtree, and declarative `bind:open`
contract. Web uses the browser's manual-popover top layer, with external
pointer/Escape dismissal routed into the C++ state. UIKit and AppKit retain
native child views in the host overlay layer rather than in normal layout.
Anchors resolve from an imperative callback or the existing declarative
ElementRef; the portable projection supports bounded edge/center/absolute
placement, RTL alignment, flipping and viewport shifting.

SDL remains the backend for named destinations, custom Canvas presentation,
deferred exit painting, full FocusScope policies and detailed overlay
ordering. Portable code rejects unsupported custom Canvas/deferred-exit and
named destination options explicitly. Platform focus, accessibility, and
light-dismiss behavior remain dependent on native event delivery; in
particular Apple window-level focus traversal is not a full FocusManager
port. Browser modal dialogs use the actual native dialog focus trap.
No user-authored JavaScript is needed.
