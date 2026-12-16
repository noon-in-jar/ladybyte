# Architecture

Arrows point from each consumer to its dependency. The dashed edge
marks a build ordering constraint.

```{graphviz}
:alt: The application links the enabled archives through ladybyte. All depend on version generation. Only Core reads the generated header.

digraph dependencies {
  bgcolor="transparent"
  node [shape=box style="rounded,filled" fillcolor="#FFF7EE" color="#9B7CFF" fontname="Helvetica"]
  edge [color="#9373e7"]
  Application -> ladybyte
  ladybyte -> {"ladybyte-core" "ladybyte-text" "ladybyte-ui" "ladybyte-app" "ladybyte-platform" "ladybyte-graphics" "ladybyte-image"}
  "ladybyte-app" -> "ladybyte-version" [style=dashed]
  "ladybyte-app" -> "ladybyte-platform"
  "ladybyte-platform" -> {"ladybyte-core" "ladybyte-graphics"}
  "ladybyte-platform" -> "ladybyte-version" [style=dashed]
  "ladybyte-platform" -> "Native window APIs" [label="optional"]
  "ladybyte-core" -> "ladybyte_version.h" -> "ladybyte-version"
  "ladybyte-core" -> "spdlog" [label="private"]
  "ladybyte-text" -> "ladybyte-graphics"
  "ladybyte-image" -> {"ladybyte-core" "ladybyte-graphics"}
  "ladybyte-graphics" -> "ladybyte-version" [style=dashed]
  "ladybyte-image" -> "ladybyte-version" [style=dashed]
  "ladybyte-text" -> "ladybyte-version" [style=dashed]
  "ladybyte-text" -> "Pango, HarfBuzz, Fontconfig and Cairo" [label="private"]
  "ladybyte-ui" -> {"ladybyte-app" "ladybyte-text" "ladybyte-graphics"}
  "ladybyte-ui" -> "ladybyte-version" [style=dashed]
}
```

## Public boundary and lifetime

Consumers compile against each module’s `include/` directory. Its `src/` tree and the generated
header in the binary tree are implementation details. CMake runs
`cmake/modules/Version.cmake` at configure time and again during builds.
Only Core gets the private generated include path.

{cpp:func}`ladybyte::core::version` returns borrowed static storage.
Platform owns a private surface per window. The caller pumps desktop events on the main thread.
Mobile and browser hosts supply their own event loops. The [event guide](../modules/events.md) describes how callbacks enter the runtime.

## Declare a narrow module dependency

This CMake fragment links App, which brings in Platform, Core and Graphics.

```cmake
add_executable(my_app main.cpp)
target_compile_features(my_app PRIVATE cxx_std_23)
target_link_libraries(my_app PRIVATE ladybyte::app)
```

```{toctree}
:caption: Decision records

decisions/0001-documentation-system
decisions/0002-platform-and-app
decisions/template
```

## Core I/O and diagnostics

Core owns the logging session in `modules/core/src/io/logging/logger.cpp`. Its name map keeps
unregistered spdlog loggers alive independently of any host registry.
This isolates names, defaults and shutdown when an embedding application
also uses spdlog. Weak handles take temporary ownership during writes.
An active flag prevents a pending write from keeping an expired handle
usable. The session mutex protects lifecycle operations only.

The public templates use C++23 toolchains with standard `<format>` and
`<source_location>` support. The private implementation translates levels
and delegates synchronous output, sink locking, filtering and flushing to
spdlog. No allocation hooks, assertion handlers or fatal paths call logging.

Fatal allocation failures use the emergency stderr path before invoking
`std::terminate`. See the [Core layout](https://github.com/noon-in-jar/ladybyte/blob/main/ARCHITECTURE.md#41-core-layout)
for subsystem ownership and dependency rules.
