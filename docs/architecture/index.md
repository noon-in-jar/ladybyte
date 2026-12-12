# Architecture

Arrows point from each consumer to its dependency. The dashed edge
marks a build ordering constraint.

```{graphviz}
:alt: The application links both archives through ladybyte. Both depend on version generation. Only Core reads the generated header.

digraph dependencies {
  bgcolor="transparent"
  node [shape=box style="rounded,filled" fillcolor="#FFF7EE" color="#9B7CFF" fontname="Helvetica"]
  edge [color="#9373e7"]
  Application -> ladybyte
  ladybyte -> {"ladybyte-core" "ladybyte-ui"}
  "ladybyte-core" -> "ladybyte_version.h" -> "ladybyte-version"
  "ladybyte-ui" -> "ladybyte-version" [style=dashed]
}
```

## Public boundary and lifetime

Consumers compile against `include/`. The sources in `src/` and the generated
header in the binary tree are implementation details. CMake runs
`cmake/Version.cmake` at configure time and again during builds.
Only Core gets the private generated include path.

{cpp:func}`ladybyte::core::version` returns borrowed static storage.
There is no engine instance, worker thread, event loop or shutdown order
to manage. Future modules should define thread affinity and ownership
before exposing handles.

```{toctree}
:caption: Decision records

decisions/0001-documentation-system
decisions/template
```
