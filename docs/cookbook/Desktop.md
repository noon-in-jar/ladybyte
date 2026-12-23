# Build a desktop window and wire a toolbar

Install CMake 4, a C++23 compiler, SDL3, Cairo, GLib/GObject, PangoCairo
(Pango 1.50+), HarfBuzz and fonts covering Latin and Persian. From the repository root run

```sh
cmake -S . -B build -DBUILD_TESTING=OFF
cmake --build build --target ladybyte-desktop
./build/modules/application/ladybyte-desktop
```

## Assemble the window

1. Ask [Application](../manual/application/Application.md) for a host. Stop if creation fails.
2. Call `(*window)->createElement<ui::Panel>()` to create the window's root.
3. On that [Panel](../manual/ui/Panel.md), create the [MenuBar](../manual/ui/MenuBar.md),
   [Toolbar](../manual/ui/Toolbar.md) and expanding content panel in display order.
4. Create buttons on the toolbar and the greeting label on the content panel.
   Keep the event connections alive through `app.run()`.

```text
WindowUiHost
└── Panel
    ├── MenuBar
    │   └── View → Show toolbar (Ctrl+T)
    ├── Toolbar
    │   ├── Button (File)
    │   ├── Button (Edit)
    │   └── Button (View)
    └── Panel
        └── Label
```

Choose **View → Show toolbar** to hide the toolbar. Press **Ctrl+T** to
restore it. Both actions invoke the same menu listener. Click **Edit** on
the toolbar to change the greeting. Release a pressed button outside its
bounds to cancel the click.

## Complete source

This listing comes from `modules/application/examples/desktop.cc`.
See [Application signatures](api:application::Application).

<!-- desktop -->
