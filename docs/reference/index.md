# Build and API reference

## Build an in-memory Platform example

```sh
cmake -S . -B build/doc-smoke -DBUILD_TESTING=OFF \
  -DLADYBYTE_WINDOWING=OFF -DLADYBYTE_PLATFORM_EXAMPLES=ON \
  -DLADYBYTE_MATH=OFF -DLADYBYTE_IMAGE=OFF
cmake --build build/doc-smoke --target ladybyte-platform-headless-testing
```

```{toctree}
api
../modules/platform/api/index
```

## Configuration

| Setting | Effect |
| --- | --- |
| `LADYBYTE_MATH` | Build and export the [Math module](../modules/math.md). On by default outside Core-only builds. |
| `BUILD_SHARED_LIBS` | Select shared linkage for Math. Math is static by default. |
| `LADYBYTE_TEXT` | Build standalone typography. Off by default and included automatically with UI. |
| `LADYBYTE_UI` | Enable the CPU drawing and widget library. Off by default. |
| `LADYBYTE_WINDOWING` | Build and link App by default. Disable to omit native dependencies. |
| `LADYBYTE_WAYLAND`, `LADYBYTE_X11` | Enable automatic detection of each Linux backend by default. |
| `LADYBYTE_PLATFORM_EXAMPLES` | Build optional Platform documentation examples. Off by default. |
| `LADYBYTE_WINDOW_EXAMPLE` | Build the desktop example and display check. Off by default. |
| `BUILD_TESTING` | CTest option, on by default for a top-level build. Disable to skip Catch2. |
| `CMAKE_CXX_STANDARD` | Set to 23 in the project. The standard is required and extensions are disabled. |
| `LADYBYTE_ENABLE_PROFILING` | Enable diagnostics scope profiling. On by default. |
| `LADYBYTE_VERSION` | Computed by CMake from Git metadata, not a user option. |

`<ladybyte/core/config.h>` exposes numeric compile-time flags. Each
`LADYBYTE_PLATFORM_*` and `LADYBYTE_ARCH_*` flag evaluates to 0 or 1 for
the current compilation target. `LADYBYTE_DEBUG` and
`LADYBYTE_ENABLE_ASSERTIONS` follow that translation unit's `NDEBUG` setting.
The Core CMake target propagates `LADYBYTE_ENABLE_PROFILING` and the allocator
configuration reflected in `LADYBYTE_ENABLE_MEMORY_TRACKING`.

Use `ladybyte::ladybyte` in `target_link_libraries` to link all enabled modules,
or select `ladybyte::core`, `ladybyte::math`, `ladybyte::text`, `ladybyte::ui` and `ladybyte::app` individually.
Both `ladybyte::platform` and its compatibility name `ladybyte::app` select the
same window library, which supports headless windows even with native windowing disabled. These aliases preserve
the original build target names. Build one archive with
`cmake --build build --target ladybyte-core` or substitute `ladybyte-ui`.
Run `cmake --build build --target ladybyte-version` to refresh metadata alone.
Rebuild Core afterwards to embed the new value.

There is no LadyByte command-line executable, runtime configuration file,
or rendering backend selector.
