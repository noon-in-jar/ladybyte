# Build a navigable interface

Build the four examples with LBX enabled. Each uses the existing desktop host,
an external CSS file and the same [navigation API](../manual/ui/Navigation.md).

```sh
cmake -S . -B build -DLADYBYTE_BUILD_LBX=ON -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build -R '^navigation[.]' --output-on-failure
```

Run the binaries under `build/examples/navigation` without `--smoke` for
interactive use. The smoke tests create a dummy SDL window and render a frame.

## Desktop sidebar and nested settings

Start with `desktop.lbx`. Create a controller in the component, register
`/`, `/settings` and `/settings/display`, then reset to the root. Place
NavigationBar and Breadcrumb above NavigationSplitView. Pass the same
controller to the Sidebar links and the detail outlet. Give Settings the
prefix flag so it stays highlighted on Display. Bind Back and Forward to
the controller's availability queries. Check Lock display to exercise
the entry guard. The Go menu uses the same table.

## Build a game menu

Use `game.lbx`. Push the main identifier once. Return a FocusScope with
contain and wrap from the factory. Give buttons stable IDs and use
`focusDown="load"` to override a single edge. Push settings and pop when
leaving a submenu. A retained main page keeps its button instances.
Escape moves back through history. The sample's Play and Load Game pages
demonstrate navigation only.

## Map a gamepad and a keyboard mnemonic

Enable directional keys on the [FocusManager](api:ui::FocusManager).
For a window hosted by Application, call `app.setGamepadTarget(host.id())`.
The adapter translates delivered south, east and D-pad presses to Enter,
Escape and arrows. The dominant left stick axis repeats after 350 ms at
110 ms intervals. Change buttons, deadZone, delay and interval on app.gamepad.
In a custom loop feed GamepadNavigation::input and call tick with a steady
clock. The current platform initializes video only. Device initialization
and opening remain the host's responsibility.

```cpp
pages->shortcut = [weak = std::weak_ptr(pages)](const ladybyte::ui::Input& key) {
  if (key.modifiers != ladybyte::ui::Modifiers{.alt = true} || key.key != 's')
    return false;
  auto owner = weak.lock();
  return owner && bool(owner->navigate("settings"));
};
```

Keep a single handler per region and handle duplicate letters in a stable
order. Use focusById for a control shortcut. Focused controls consume input
before the region handles it.

## Edit multiple documents

In `editor.lbx`, TabView uses a local controller. Each document's factory
captures its own State of string. Replacing the visit rebuilds the input
with its previous value. Provide closable Tab records and a close callback
to manage a dynamic list. Remove a selected tab only after the replacement
has succeeded.

## Confirm unsaved changes

The editor sets a dirty flag on TextChanged. For a confirmation flow,
store the proposed destination and open a bound Dialog when rejecting the
switch. Never invoke navigation recursively from the guard.

```cpp
documents->guard = [dirty, pending, open](auto, const auto& next) {
  if (!dirty.get()) return ladybyte::ui::NavigationDecision{};
  pending.set(next.destination);
  open.set(true);
  return ladybyte::ui::NavigationDecision{"Unsaved changes"};
};
```

On Discard, clear dirty, close the dialog and retry replace with the saved
ID. On Cancel, close the dialog only. Save parameters too for parameterized
targets. This recipe assumes identifier-based tab replacement.

## Build a master-detail asset browser

Give the detail area its own controller, register `/assets/:id` and start
with an empty outlet. In TreeNavigation, pass the detail controller to
each link. Keep branch expansion in separate boolean state. Read the
decoded asset ID from `entry.route.path.at("id")` in the inspector factory.
Use the normal VFS to fetch assets referenced by your application model.

## Validate a multi-step wizard

Use `wizard.lbx`. Bind the first input to a shared name and recompute the
list of steps when Advanced changes. Keep the current step in that list.
Disable Next until the name is present and guard direct jumps as well.
Previous pops the optional visit. Cancel resets values and the stack.
Finish selects a new root.

## Restore focus and scroll

Give each focusable control and scrolling panel a unique ID within the page.
Navigate away, call update and return with back. Run update then layout
before checking focus and scrollOffset. Restoration clamps saved offsets
to the new extent. Set restoreFocus to false for an inspector that should
leave focus on its master. Set restoreScroll to false to skip position
capture. A modal trap still owns focus during page changes.

For individual properties and limitations see the
[component reference](../manual/ui/NavigationComponents.md).
