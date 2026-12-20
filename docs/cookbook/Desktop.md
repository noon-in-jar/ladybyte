# Build a desktop window and wire a toolbar

Install CMake 4, a C++23 compiler, pkg-config, SDL3, Cairo, PangoCairo
(Pango 1.50+), HarfBuzz and fonts covering Latin and Persian. From the repository root run

```sh
cmake -S . -B build -DBUILD_TESTING=OFF
cmake --build build --target ladybyte-desktop
./build/modules/application/ladybyte-desktop
```

## Assemble the window

1. Ask [Application](../manual/application/Application.md) for a host. Stop if creation fails.
2. Place a [Toolbar](../manual/ui/Toolbar.md) before an expanding [Panel](../manual/ui/Panel.md).
3. Connect each [Button](../manual/ui/Button.md) before transferring ownership.
   The vector keeps subscriptions alive through the event loop. The borrowed label
   stays in the same tree as the buttons.
4. Install the root and run. Click Edit to change the greeting. Press a button
   and release outside it to verify cancellation.

## Complete source

This listing comes from `modules/application/examples/desktop.cc`.
See [Application signatures](api:application::Application).

<!-- desktop -->
