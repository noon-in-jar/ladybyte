# Resource identities

```{module-badge} platform
```

Platform assigns a typed runtime identity to each logical window, tracked
display, presentation instance, supported input device and active touch contact. An event contains
identity values that remain safe to inspect after the resource closes or
disconnects. Native handles and contact numbers stay in the backend.

## Identity and lifetime

An identity contains an unsigned 64-bit value. Zero is reserved for an invalid
identity. A nonzero value is structurally valid, even if it is unknown to the
Context or the corresponding resource has been retired. Constructing an
identity value has no effect on a resource. Compare or hash identities of the
same type. For example, use `std::unordered_set<WindowId>` to store window IDs.

Platform allocates strictly increasing values within each type. It keeps
allocation counters across Context shutdown and startup. Allocations can run
concurrently. Each type has its own sequence for the lifetime of the process.
If a sequence is exhausted, window creation fails for window IDs. Other
resources remain unavailable through their identity APIs until process exit.
A logical window can remain open without a presentation ID.

A window keeps its identity across geometry, focus and fullscreen changes and
through changes to its native presentation instance. Closing a window
retires its ID immediately. Reopening the same C++ object starts another window
lifetime. Displays retain their IDs while the backend tracks them as connected.
A reconnect observed by that backend starts a new display lifetime. A touch
gets a new ID at its start and retires on end, cancellation or surface teardown.

## Look up windows and process events

```cpp
using namespace ladybyte::platform;

Context context;
Window first{context};
Window second{context};
const WindowConfig config{.backend = WindowBackend::Headless};
if (!first.open(config) || !second.open(config))
    return;

const WindowId firstId = first.id();
const WindowId secondId = second.id();

(void) context.pollEvents();
Event event;
while (context.nextEvent(event)) {
    if (event.metadata.window == firstId && event.is<WindowCreated>()) {
        if (auto* window = context.findWindow(firstId))
            use(window->state());
    }
    if (event.metadata.window == secondId && event.is<WindowCloseRequested>()) {
        if (auto* window = context.findWindow(secondId))
            window->resolveCloseRequest(true);
    }
}
```

The same identities are available in callback dispatch. Context registers a
window before publishing its creation event and unregisters it before
publishing destruction. A queue can contain both events when the consumer
starts, so even a creation event can describe a retired window. Context
continues delivering queued events in order. An event for a retired window
can be inspected but cannot update any live window's state.

The platform thread owns resource access and lookup. Window objects belong
to their callers and borrow the Context. Destroy all Window objects and other
borrowers before destroying the Context. The Context owns its display records,
native connections and queue. Borrowed lookup pointers are valid only until
the corresponding resource closes or disconnects. Check again after calls
that can process events or let application code change resources. A closed
window's numerical ID remains safe to copy between threads and to compare
with values stored in historical events.

## Presentation instances

Surface lifecycle events carry their instance in the payload’s `surface`
field and their owner in `event.metadata.window`. Native surface lifecycle
and framebuffer resize events also provide `event.metadata.surface`. For
example, after Android replaces the native window, `SurfaceDestroyed` carries
the old surface ID and `SurfaceCreated` carries a new one. Both events carry
the same logical window ID. A resize within one presentation lifetime
preserves the surface ID.

`Window::surfaceId()`, `Window::hasSurface()` and `WindowState::surface`
describe the lifecycle consumed through the Context event queue. Upon close,
the window has no dispatched surface. Use the event's identity to inspect
historical transitions and `Context::findSurfaceWindow()` to resolve an
instance that is live now. A caller-owned queue receives the same IDs and
manages consumption itself. App maintains its own `WindowState` snapshots
when consuming its queue.

## Backend coverage

Wayland tracks output globals and their removal. X11 tracks logical screens
for the X connection, so one identity can cover multiple physical monitors.
Both register displays present at connection startup as the initial configuration.
Connection events then describe additions observed after startup.
Cocoa, Win32 and UIKit use the display lists available to their window
adapters. Changes between snapshots can be observed only when the host
reports the transition or a fresh snapshot sees it. Display-wide notifications
can carry an invalid display ID when the host reports a configuration change
without naming an individual display. Android, Web and Headless provide no
individually tracked displays.

XInput2 assigns a runtime `DeviceId` to an independently identified touch
source when it first produces a contact. The X connection retires the ID on
device removal or disablement. Core X11 keys and pointer events represent
aggregate sources. Wayland touch IDs use the seat as part of the private
contact key. Cocoa, UIKit and Web publish invalid device IDs. Android uses
the native device and source numbers to scope contacts within the input queue.
Its NativeActivity integration has no physical-device removal notifications,
so those numbers stay private. Win32 raw mouse motion currently uses an
unspecified device ID. Its existing registration supplies relative motion
without a device lifetime feed. Headless device IDs are supplied only by
synthetic publishers. `CursorId` and `GamepadId` are reserved. Gamepad events
use `EventMetadata::device`.

## Migrate callers

Use `window.open(config, queue)` for a caller-owned queue and read
`window.id()` after the open succeeds. Change integer event filters and App
input lookups to use an identity from the resource or event. Use `DeviceId{}`
to filter for unspecified sources and `std::nullopt` to accept every source.
For synthetic input, construct typed values explicitly with braces. Use
`.value` when formatting an ID for diagnostics.

Apply resize events only to the presentation instance they describe. For
example, after a surface is recreated, a delayed resize for the retired
instance can still be inspected without affecting the active framebuffer.

```cpp
if (const auto* resized = event.get<SurfaceResized>()) {
    if (const auto* window = context.findSurfaceWindow(resized->surface))
        resizeRenderer(window->id(), resized->width, resized->height);
}
```

See the [resource identity API reference](api/identities.md).
