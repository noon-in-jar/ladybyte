# Your first native application

## Check the linked version

```{literalinclude} ../getting-started/example/main.cpp
:language: cpp
```

```sh
cmake -S docs/getting-started/example -B build/first
cmake --build build/first
./build/first/first_app
```

Compare {cpp:func}`ladybyte::core::version` with
`build/first/ladybyte-build/version.txt`.

## Open a desktop window

See [Platform getting started](../modules/platform/getting-started.md) for managed applications and backend setup.

Install the [platform prerequisites](../platforms/index.md), then run these
commands from the repository root with a single-configuration generator.

```sh
cmake -S . -B build -DLADYBYTE_WINDOW_EXAMPLE=ON -DBUILD_TESTING=OFF
cmake --build build --target ladybyte-window
./build/ladybyte-window
```

For Visual Studio add `--config Release` and run `build\Release\ladybyte-window.exe`.

```{literalinclude} ../../examples/hello-window/main.cpp
:language: cpp
```

{cpp:func}`ladybyte::app::Window::open` returns false if creation fails.
Check for a running display server and a compiled backend on Linux.
The example pumps events until the window closes and sleeps between polls
to avoid busy waiting. The window starts blank. Use a host callback on
mobile and Web instead of this desktop loop.
