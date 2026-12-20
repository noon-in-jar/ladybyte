# Display lists and desktop UI

Build from the repository root with CMake 4, a C++23 compiler, SDL3,
pkg-config, Cairo, PangoCairo (Pango 1.50+) and HarfBuzz development files.
Install fonts covering the text you intend to display. The example uses
Latin and Persian text.

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
./build/modules/application/ladybyte-desktop
```

The [example](../modules/application/examples/desktop.cc) builds a vertical
panel with a menu bar, a horizontal toolbar and an expanding content panel.
Choose **View → Show toolbar** or press **Ctrl+T** to toggle the toolbar.
Select the toolbar button File,
Edit or View to change the greeting. Drag off a pressed button and release to
cancel. Space and Enter activate a focused button.

## Ownership and input

Use the application, UI, font resources and software surface on the main
thread. [Application](../modules/application/include/ladybyte/application.h)
owns a platform context manager and a host per window. A host returned by
`createWindow` is borrowed until the window closes or the application dies.
For an existing platform window, construct a `WindowUiHost` directly, poll
through the platform context and call `renderIfNeeded` while the window lives.

The loop polls the existing dispatchers, removes closed windows, executes
due one-shot timers and paints dirty visible windows. It then
[waits without dequeuing](https://wiki.libsdl.org/SDL3/SDL_WaitEvent)
until input or the next deadline. Timers belong to the application and can
outlive individual windows. Avoid capturing borrowed window or widget pointers
in timers. Use `scheduleAfter` on the main thread. There is no worker queue.

[ui::Context](../modules/ui/include/ladybyte/ui.h) owns the root directly.
The window host forwards `createElement<T>()` to this context. Creating a second root throws `std::logic_error`. Each panel owns the children it creates and returns typed references that remain valid until destruction. Parent links, focus, hover and
primary pointer capture are borrowed. Hiding, disabling or detaching a subtree
clears those references to its elements. Removal returns ownership and
disconnects the subtree from its context. Input delivery is synchronous.
Defer removal and root replacement until dispatch returns. Attempting either
during dispatch throws a logic error. Keep click connections alive and keep
the publisher alive while its listeners run. See [core events](../modules/core/README.md).

Pointer down sets focus and capture. Motion and release route to the captured
element while hover tracks the hit target. Focus loss cancels capture. Input
bubbles through parents until consumed. A future game host can call
`dispatchEvent` before gameplay and skip consumed input. Key values are
layout key codes. Text entry and composition require separate events.

## Menu bars

Include `<ladybyte/ui/menu/menu_bar.h>` and add a bar to a vertical panel.
The bar owns its menus and items. Keep the event connection alive.

```cpp
// After checking that app.createWindow() succeeded.
auto& root = (*window)->createElement<ui::Panel>();
auto& bar = root.createElement<ui::MenuBar>();
auto& label = root.createElement<ui::Label>("Grid off");
auto& view = bar.addMenu("View");
auto& grid = view.addItem("Grid", ui::MenuItemType::Checkable);
grid.setShortcut(ui::Shortcut{'g', {.ctrl = true}});
auto connection = grid.invoked.subscribe<ui::MenuInvoked>(
  [&label](const ui::MenuInvoked& event) {
    label.setText(event.item.checked() ? "Grid on" : "Grid off");
  });
view.addSeparator();
auto& zoom = view.addSubmenu("Zoom");
zoom.addItem("100%", ui::MenuItemType::Radio).setChecked(true);
zoom.addItem("200%", ui::MenuItemType::Radio);
```

Click a title to open it, hover to switch menus or expand submenus, and click
a command to invoke it. Escape, focus loss and outside clicks dismiss the menu.
Popups draw above the tree. Keep menus short enough to fit the viewport.

Clicks and shortcuts publish the same synchronous `MenuInvoked` event after
updating checked state. Radio items in each menu form one group. Use
`submenu.entry()->setEnabled(false)` to disable a whole submenu.
Only normal, checkable and radio items accept shortcuts. Use
`setShortcut(std::nullopt)` to clear one. The optional third field of
`Shortcut` overrides the entire displayed key combination.

On key down, the first enabled match in depth-first tree order takes
precedence over focused input. Hidden and disabled ancestors exclude their
descendants. Repeats are consumed without another invocation. Match the
layout key and Ctrl, Shift, Alt and Meta flags exactly. The window host
combines left and right modifiers and ignores lock keys.

## Layout and drawing

Configure `Panel` with orientation and spacing. Child `Box` limits default
to zero minimum and positive infinity maximum. Margins lie outside bounds.
Measure computes desired sizes, then arrange assigns remaining main-axis
space to expanding children and applies cross-axis alignment. The root
fills the viewport. Overflow clips by default. Enable [scrolling](manual/ui/Element.md) on any element.
See [UI styles](manual/ui/Styles.md) and [overlays](manual/ui/Overlay.md). State colors come from `Theme`. Text, font, padding, visibility
and box changes invalidate layout. Hover, focus and background changes
only invalidate paint.

To host without a window, build `modules/ui` alone. It uses the header-only
graphics recording target `ladybyte::drawing`, core, text and CSS. Call `resize`
with logical dimensions, then `paint` with a fresh
[Canvas](../modules/graphics/include/ladybyte/graphics/canvas.h) borrowing
a display list. Painting runs pending layout first. Commands own their
geometry and glyph data. Clear the list before recording another frame.

[TextLayoutEngine](../modules/text/include/ladybyte/text.h) owns a Pango
font map for selection and fallback. A negative width is unconstrained.
Invalid UTF-8, embedded NULs or invalid font sizes throw `std::invalid_argument`.
Pango shapes through HarfBuzz. Each visual run retains its exact resolved
font, baseline, direction and glyph advances. Clusters are absolute UTF-8
byte offsets and can decrease within a run. Run positions account for the
[logical origin](https://docs.gtk.org/Pango/method.Layout.get_extents.html).
Font handles are process-local, with no portable file identity or atlas key.

[The Cairo backend](../modules/graphics/src/backends/cairo/renderer.cc)
uses [positioned glyphs](https://docs.gtk.org/PangoCairo/func.show_glyph_string.html).
Colors use straight alpha and sRGB bytes. Cairo composites over an opaque
background in a fresh native-endian RGB24 image. SDL blits its XRGB words
using the actual stride into the current window surface. Call `present`
after successful playback. Immediate surface fills replace pixel values.
The host converts pointer coordinates using pixel size divided by window
size and display scale. Playback applies display scale once.

## Future work

A GPU executor can consume the same lists for an independent game viewport
or a world-space texture. Bitmap or SDF/MSDF atlases would rasterize the
resolved glyphs after shaping. Scene2D, Scene3D, engine composition and GPU
resources remain separate from UI. Docking, accessibility,
advanced editing, grapheme carets and IME integration are deferred.
