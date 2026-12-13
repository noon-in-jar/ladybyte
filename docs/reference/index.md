# Build and API reference

```{toctree}
api
```

## Configuration

| Setting | Effect |
| --- | --- |
| `LADYBYTE_TEXT` | Build standalone typography. Off by default and included automatically with UI. |
| `LADYBYTE_UI` | Enable the CPU drawing and widget library. Off by default. |
| `LADYBYTE_WINDOWING` | Build and link App by default. Disable to omit native dependencies. |
| `LADYBYTE_WAYLAND`, `LADYBYTE_X11` | Enable automatic detection of each Linux backend by default. |
| `LADYBYTE_WINDOW_EXAMPLE` | Build the desktop example and display check. Off by default. |
| `BUILD_TESTING` | CTest option, on by default for a top-level build. Disable to skip Catch2. |
| `CMAKE_CXX_STANDARD` | Set to 23 in the project. The standard is required and extensions are disabled. |
| `LADYBYTE_VERSION` | Computed by CMake from Git metadata, not a user option. |

Use `ladybyte::ladybyte` in `target_link_libraries` to link all enabled modules,
or select `ladybyte::core`, `ladybyte::text`, `ladybyte::ui` and `ladybyte::app` individually.
Both `ladybyte::platform` and its compatibility name `ladybyte::app` select the
same window library, which supports headless windows even with native windowing disabled. These aliases preserve
the original build target names. Build one archive with
`cmake --build build --target ladybyte-core` or substitute `ladybyte-ui`.
Run `cmake --build build --target ladybyte-version` to refresh metadata alone.
Rebuild Core afterwards to embed the new value.

There is no LadyByte command-line executable, runtime configuration file,
or rendering backend selector.
