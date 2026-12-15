# Platform changes and migration

This checkout exposes Platform as the preferred module name. The building
library remains `ladybyte-app`, and the original `ladybyte::app` target remains
a compatibility alias. The C++ namespace and public include paths remain
`ladybyte::app` and `ladybyte/app/`, respectively.

Existing standalone `Window` loops can adopt `Application` when they need
managed state, filters and input snapshots. Start the Application, open by
configuration, retain its subscriptions and route via the execution loop.
In hosted programs retain the application in host storage. See the
[standalone](examples/hello-window.md) and [managed](examples/hello-application.md)
examples for the two entry points.

The reference shows legacy enum spellings and window state accessor
spellings where the declarations expose them. Prefer PascalCase enum
values in `Button`, `Modifier`, `Axis`, `ScrollUnit` and `Stage`,
and prefer `is_resizable()` and `is_always_on_top()` for new code.

See [LadyByte releases](../../releases/index.md) for project-wide release
information. Backend availability and test coverage are listed in
[Compatibility](compatibility.md).

## Link an existing Platform consumer

In a source build, use the preferred target name with the existing header and namespace.

```cmake
target_link_libraries(my_app PRIVATE ladybyte::platform)
```
