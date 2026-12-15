# Platform

Link `ladybyte::platform` for native and Headless windows, event collection,
and software presentation. Create one `ladybyte::platform::Context` on
the UI thread and keep it alive until its borrowers have been destroyed. See the [Platform guide](../../docs/modules/platform/index.md)
for standalone use and event queue lifetime.
