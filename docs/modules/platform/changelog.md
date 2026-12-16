# Platform changes and migration

The native window library is now `ladybyte-platform`. Use `ladybyte::platform`
with `ladybyte/platform/` headers and the `ladybyte::platform` namespace.
Link `ladybyte::app` for Application, input state and dispatch.
See [App migration](../app/index.md) for source
compatibility and rebuild requirements.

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
