# Build an editor with LBX

This recipe uses the checked-in `examples/lbx_desktop` application.
It displays a document list, a menu, a toolbar and an inspector. Choose
a document to change the selection, reverse the list, then toggle the
inspector in the View menu. Save changes the status label only. This
example performs no disk writes.

Clone [LBX](https://github.com/noon-in-jar/lbx) beside Ladybyte as `../lbx`
or set `LADYBYTE_LBX_SOURCE_DIR` in CMake to its checkout.

```sh
cmake -S . -B build -DLADYBYTE_BUILD_LBX=ON
cmake --build build --target ladybyte-lbx-desktop
./build/examples/lbx_desktop/ladybyte-lbx-desktop
```

## Add the target

For an existing application, enable LBX before `add_subdirectory` on
Ladybyte and add the helper call after declaring ordinary sources. The
example embeds its stylesheet at configure time. The executable needs
no compiler or CSS file beside it at launch.

<!-- lbx CMakeLists.txt -->

## Share native data and declarations

Keep data in `document.h` and definitions in `document.cc`.

<!-- lbx document.h -->

<!-- lbx document.cc -->

Expose the class in `editor.lbxh`. Its explicit return type lets a native
caller mount the component while its render definition lives in another
translation unit.

<!-- lbx editor.lbxh -->

## Mount from ordinary C++

The generated header is visible to `main.cc` with its original spelling.
The application owns the window and its UI context.

<!-- lbx main.cc -->

## Compose the editor

Include the LBX headers from `editor.lbx`. The selection uses a fine-grained
binding. A change to inspector visibility schedules a render instead.

<!-- lbx editor.lbx -->

## Wire menu and toolbar commands

In `components/menu_bar.lbxh`, the menu item listens for native invocations.
The mounted editor outlives these connections.

<!-- lbx components/menu_bar.lbxh -->

In `components/toolbar.lbxh`, capture the slot by value so Save can check
the current label at click time.

<!-- lbx components/toolbar.lbxh -->

## Pass typed properties and render a collection

In `components/inspector.lbxh`, the title has a default. Copying the
selection State shares the underlying value.

<!-- lbx components/inspector.lbxh -->

In `components/hierarchy.lbxh`, keep the stable document ID as the key.
Copy the displayed name into the callback before the container changes.

<!-- lbx components/hierarchy.lbxh -->

## Style the workspace

Use `styles/editor.css` for shared rules and `styles/style.h.in` to place
the source in a C++ raw string. The application loads it once.

<!-- lbx styles/editor.css -->

<!-- lbx styles/style.h.in -->

Run `ctest --test-dir build -R lbx.desktop --output-on-failure` for a
dummy-driver smoke test. See the [language reference](../manual/lbx/Language.md)
for expression boundaries and generated include paths.
