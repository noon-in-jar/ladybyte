# Keyboard focus

The APIs on this page describe native UI; they are not yet implemented by the Web backend.

Each [Context](Context.md) owns one [FocusManager](api:ui::FocusManager).
Focus selects a keyboard target inside that context. It does not activate
a native window. Use the UI thread. Borrow elements only while attached.

## Acquire, query and release

```cpp
ui::Context tree;
tree.resize({360, 240});
auto& panel = tree.createElement<ui::Panel>();
auto& save = panel.createElement<ui::Button>("Save");
auto& cancel = panel.createElement<ui::Button>("Cancel");
auto& focus = tree.focusManager();
if (focus.canFocus(save)) save.requestFocus();
bool saving = focus.focused() == &save && save.isFocused();
focus.requestFocus(cancel);
save.clearFocus();  // Cancel still owns focus.
focus.clearFocus();
```

A request returns false for a foreign or detached target, a non-focusable
widget, a hidden or disabled branch, or a target outside the active trap.
Hiding, disabling or detaching the owner or an ancestor releases focus.
A trap can choose another available child. Removal also discards remembered
references to the detached branch. Input cancellation releases focus.
Contexts never transfer focus to one another.

## Configure eligibility and order

```cpp
auto& heading = panel.createElement<ui::Label>("Commands");
heading.setFocusable(true);
heading.setTabIndex(-1);
heading.requestFocus();
save.setTabIndex(2);
cancel.setTabIndex(1);
save.setAutoFocus(true);
cancel.setFocusable(false);
cancel.setFocusable(std::nullopt);  // Restore the control default.
```

- Buttons, toggles, sliders, spin boxes, combo boxes, selects, color and date
  pickers and menu bars accept
  focus by default. Labels, panels, toolbars, progress bars and separators
  require opt-in. A generic interactive Element accepts pointer and explicit
  focus, with a default index of -1 until explicitly made focusable.
- Positive indices come first in ascending order. Equal priorities retain
  depth-first tree order. Zero follows positives. Negative indices allow
  pointer and explicit focus but skip keyboard and spatial traversal.
- `autoFocus` requests initial focus on attachment or when switched on.
  A pending request waits for eligibility. The first eligible request in
  tree order wins a batch. Configure a detached subtree before adding it
  to batch its requests. An unchanged property does not refocus on rerender.
- `focusable()`, `tabIndex()` and `autoFocus()` read configuration.
  `state().focused`, `state().focusVisible` and `state().focusWithin` are
  computed. A pointer press captures independently of focus. Its nearest
  focusable target gets pointer focus. Pressing empty space outside a trap
  clears focus.

## Navigate

```cpp
focus.focusNext();
focus.focusPrevious();
tree.dispatchEvent(ui::Input{ui::Action::KeyDown, {}, 9, false, {.shift = true}});
focus.setDirectionalNavigation(true);
focus.move(ui::FocusDirection::Down);
```

Tab moves forward and Shift+Tab moves backward. Ctrl, Alt and Meta
combinations bypass default navigation. With no current tab stop, start
at the first or last candidate. Context traversal wraps. The root precedes
the overlay in tree order. A successful move requests keyboard focus.
The next layout reveals the target through scrollable ancestors.

Map a gamepad direction to `move` directly. Arrow key fallback is opt-in.
Spatial moves choose the nearest center in the requested half-plane, with
tab order breaking ties. They stop at an edge. Without focus, a direction
starts at the first tab stop.

Menu shortcuts and routed input run before fallback navigation. A custom
control can consume Tab in its existing [input handler](Input.md).

```cpp
struct Editor : ui::Element {
  Editor() { setFocusable(true); }
  bool onEvent(const ui::Input& e) override {
    if (e.action != ui::Action::KeyDown || e.key != 9) return false;
    setText(text() + "\t");
    return true;
  }
};
```

## Group, contain and restore

A [FocusScope](api:ui::FocusScope) is a panel. It starts active, with
wrapping enabled and containment, trapping and restoration off.

```cpp
save.requestFocus();
auto& tools = panel.createElement<ui::FocusScope>();
tools.setContain(true);
tools.setWrap(false);
tools.setRestoreFocus(true);
auto& edit = tools.createElement<ui::Button>("Edit");
tools.enter();
auto& choice = tools.createElement<ui::FocusScope>();
choice.setRestoreFocus(true);
choice.createElement<ui::Button>("Accept").setAutoFocus(true);
choice.setTrap(true);
choice.setActive(false);  // Return to Edit.
tools.setActive(false);   // Return to Save.
tools.setActive(true);
tools.enter();            // Recall Edit.
```

- `enter()` chooses the last eligible descendant, then an eligible
  autoFocus target, then the first tab stop. An empty scope returns false.
- `setContain(true)` limits navigation once inside. Explicit requests can
  leave. `setWrap(false)` makes sequential moves stop at either end of a
  contained or trapped group. The closest such ancestor sets the boundary.
- `setTrap(true)` also blocks outside focus requests and selects an initial
  target if needed. The last available trap in depth-first order wins,
  so a nested trap takes precedence over its parent. Keep one sibling
  trap active at a time. An empty trap can leave focus null.
- `setRestoreFocus(true)` remembers the previous target for deactivation,
  hiding, disabling or removal. Restoration requires a still eligible
  target. Suspending a policy leaves the children in the layout and
  available for ordinary navigation. Hide the branch to exclude it.
- A trap governs focus only. Use a modal [overlay](Overlay.md) to block
  background pointer events and shortcuts. Popup overlays allow focus to
  leave. Both kinds save the previous focus. Overlay close requests made
  during input run after delivery. Standalone focus listeners can request
  closure for the next update, layout or input.

## Observe transitions

```cpp
auto gained = save.events.subscribe<ui::FocusGained>([&](const auto& event) {
  if (event.reason == ui::FocusReason::Keyboard) tree.invalidatePaint();
});
auto leaving = panel.events.subscribe<ui::FocusOut>([](const auto& event) {
  if (!event.next) event.stopPropagation();
});
```

Keep each connection alive. The manager commits the next target first.
It sends legacy Blur, then FocusLost and FocusOut on the departing side,
then legacy Focus, FocusGained and FocusIn on the incoming side. Null
endpoints skip their side. Lost and Gained stay local. Out and In start
at the target and bubble through parents, including shared ancestors.
Stopping propagation finishes the current dispatcher and skips later
ancestors for that event. These notifications cannot veto the change.

[FocusChange](api:ui::FocusChange) carries borrowed `previous` and `next`
pointers for synchronous use. `reason()` reports the latest origin.
Keyboard includes navigation, Pointer identifies presses, Programmatic
is the default for explicit requests, Automatic covers initial selection,
Restore covers scope recall and Invalidated covers forced release.
Requesting the same target updates the origin without another event pair.

Nested requests wait until both sides finish. The latest pending request
wins and is checked again. After 32 passes the manager drops further
requests in the chain. Defer structural removal and root replacement
until delivery returns. Listener exceptions propagate to the caller.

## Style the target and its ancestors

```cpp
tree.setStyleSheet(R"(
  button:focus { color: #173c70 }
  :focus-visible { border-color: #17479a; border-width: 3px }
  panel:focus-within { background: #e9f1ff }
)");
bool showRing = save.focusVisible();
bool activePanel = panel.focusWithin();
```

On SDL, focus matches the owner. Focus-visible matches it for all origins except
Pointer. Focus-within includes the owner and its ancestors. The theme
uses a two-unit focus border by default. Matching focus rules follow
ordinary selectors and precede inline declarations. Paint-only changes
avoid layout. Geometry or font changes on affected paths request layout.
See [styles](Styles.md) for supported declarations. UIKit, AppKit and Web
project their native authored focus into the same CSS selectors; their
platform focus-visible heuristics and the limits of the portable FocusManager
API are described in [Focus state selectors](Styles.md#focus-state-selectors).

## Declarative UI and LBX

```cpp
using namespace ladybyte::ui::declarative;
ui::Context view;
ElementRef<ui::Button> ref;
setContent(view, FocusScope(Button("Save").key("save").ref(ref)
  .focusable(true).tabIndex(0).autoFocus(true))
  .active(true).trap(true).restoreFocus(true).wrap(true));
if (auto* button = ref.get()) button->requestFocus();
```

LBX uses the same builders. Scopes accept arbitrary panel children,
including custom components. Use `contain` for traversal alone.

```cpp
return <FocusScope contain wrap>
  <Button focusable tabIndex={0} autoFocus on:FocusGained={onFocus}
    on:FocusLost={onBlur}>Save</Button>
</FocusScope>;
```

Use `on:FocusIn` and `on:FocusOut` on ancestors. A keyed reorder keeps
the native widget and its focus. Replacement releases the old target.
Check references again after reconciliation. See the
[complete LBX example](../../cookbook/Focus.md).
