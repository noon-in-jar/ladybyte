# Resource identity API

```{module-badge} platform
```

Include `<ladybyte/platform.h>` or `<ladybyte/platform/identity.h>` for identity
values. See [Resource identities](../resource-identities.md) for ownership,
event processing and backend details.

| Type | Meaning |
| --- | --- |
| `ResourceId<Tag>` | Value type for one identity domain. `ValueType` is `core::u64` and `value` defaults to zero. `valid()` and explicit Boolean conversion test for a nonzero value. Comparison and `std::hash` operate on the value within one type. |
| `WindowId` | Logical application window. |
| `DisplayId` | Tracked display connection. |
| `SurfaceId` | Platform presentation instance. |
| `DeviceId` | Runtime ID for a tracked input device. An invalid ID denotes an unspecified source. |
| `CursorId` | Reserved for managed cursors. |
| `GamepadId` | Reserved for managed gamepads. Current gamepad events use `DeviceId`. |
| `TouchId` | Active touch contact. |
| `Display` | Noncopyable, Context-owned record for a tracked display. Declared in `<ladybyte/platform/display.h>`. |

| API | Behavior |
| --- | --- |
| `Window::id()` | Returns the current logical window ID, or an invalid ID while closed. |
| `Window::open(config, queue)` | Borrows the caller's queue and assigns a Platform identity. The queue must outlive the open window. |
| `Window::surfaceId()` | Returns the surface ID from the last consumed Context lifecycle transition, or an invalid ID when there is no dispatched surface. |
| `Window::hasSurface()` | Tests the last consumed Context surface state. |
| `WindowState::surfaceIdentity` | Records the surface ID in a state snapshot. |
| `Display::id()` | Returns the display's connection identity. |
| `Context::findWindow(id)` | Borrows a live window. The const overload returns a const pointer. |
| `Context::hasWindow(id)` | Tests for a live window. |
| `Context::findDisplay(id)` | Borrows a live display as a const pointer. |
| `Context::hasDisplay(id)` | Tests for a live display. |
| `Context::enumerateDisplays()` | Returns a value-owned snapshot of connected display IDs and a status. `Succeeded` with an empty list means no connected displays; other statuses distinguish unsupported, failed, wrong-thread, and uninitialized queries. |
| `Context::findSurfaceWindow(id)` | Borrows the window currently owning a live presentation instance as a const pointer. |
| `Context::hasSurface(id)` | Tests for a live presentation instance. |
| `SurfaceCreated::surface`, `SurfaceDestroyed::surface`, `SurfaceResized::surface` | Identify the presentation instance captured at publication. |
| `EventMetadata::surface` | Identifies the presentation instance for lifecycle and pixel resize events. |
| `TouchStarted::contact`, `TouchMoved::contact`, `TouchEnded::contact`, `TouchCancelled::contact` | Carry the typed contact identity. |

Lookup calls return null or false for invalid, unknown and retired identities
and for calls from outside the platform thread.

## Identity declarations

```{doxygenstruct} ladybyte::platform::ResourceId
:members:
```

```{doxygentypedef} ladybyte::platform::SurfaceId
```

```{doxygentypedef} ladybyte::platform::CursorId
```

```{doxygentypedef} ladybyte::platform::GamepadId
```

```{doxygentypedef} ladybyte::platform::TouchId
```

```{doxygenclass} ladybyte::platform::Display
:members:
```

```{doxygenenum} ladybyte::platform::DisplayEnumerationStatus
```

```{doxygenstruct} ladybyte::platform::DisplayEnumeration
:members:
```

## Enumerate connected displays

```{literalinclude} ../../../../examples/platform/display-enumeration.cpp
```

Enumeration returns identities only. Native window handles are never exposed.
The observer belongs to `Context`, so the initial snapshot and subsequent
connection, disconnection, and configuration events do not require a
`Window` or `Application`. Native callbacks update the shared display registry
first and publish lifecycle events through the Context event queue. Observer
tokens and native windows are released when the Context is destroyed.
Windows and macOS enumerate the host display list, iOS enumerates UIKit
screens, X11 uses RandR monitor objects when available and falls back to X
screens, and Wayland uses announced `wl_output` objects. When both Linux
connections are active, Wayland is authoritative; X11 is used only when its
Wayland connection is unavailable. This avoids returning duplicate physical
displays through XWayland. Web and Android sessions report `Unsupported`.
Headless-only builds return `Succeeded` with an empty list. A native build
without an active display connection reports `Unsupported`. Call on the
platform thread. Refreshes
reuse identities for displays that remain connected and publish the existing
display lifecycle events for topology changes.

Enumeration returns a fresh, value-owned snapshot. A failed native collection
or topology synchronization returns `Failed` and leaves the last committed
registry intact; a successful empty snapshot is different from failure and
unsupported enumeration. Existing IDs remain stable while a display stays
continuously in the public topology. Removed IDs are retired and never reused,
including when a native handle later reappears. During event subscriber
callbacks, enumeration reads the latest committed snapshot without collecting
native events again.

When both Linux connections have a valid snapshot, Wayland supplies the public
display topology. X11 continues tracking its native topology privately, but its
events and IDs are not exposed while Wayland is authoritative. When authority
changes, outgoing public IDs are retired and the newly exposed source gets
fresh IDs. Physical displays are not correlated across X11 and Wayland.

`MonitorEnumeration` reports the selected source's adapter availability;
`MonitorHotplug` is reported only when that source has an active native
observer. Event queues have finite capacity, so refresh the full snapshot after
an overflow instead of relying only on event deltas.

## Primary display

`Context::primaryDisplay()` returns a `PrimaryDisplay` containing `status` and
`display`. A successful result with an invalid identity means no primary display
is defined, including an empty headless environment. A valid identity resolves
through `findDisplay()` and `hasDisplay()`. `Unsupported` means the backend does
not expose primary-display semantics. Thread, initialization and collection
failures use the same statuses as enumeration.

```cpp
const auto primary = context.primaryDisplay();
if (primary.status == DisplayEnumerationStatus::Succeeded && primary.display) {
    const auto *display = context.findDisplay(primary.display);
    // Use the existing display identity.
}
```

Query `PlatformCapability::PrimaryDisplay` for availability. Windows uses the
primary monitor, macOS uses the main Core Graphics display, and UIKit uses the
main screen. X11 uses the primary RandR monitor on the default X screen, or the
default screen when monitor enumeration is unavailable. RandR with no primary
monitor returns a successful absent identity. Wayland, Android and Web report
unsupported. Headless builds support a successful absent identity.

Queries refresh native selection together with display enumeration. Subscribers
read the committed selection without collecting native events again. Re-query
after display lifecycle or configuration events. Changing the primary selection
preserves the identities of displays that remain connected.

Primary-display support is checked before refreshing native state. An active
backend without primary semantics returns `Unsupported` even if display
collection would fail. On a supported backend, a failed refresh returns `Failed`
and preserves the last committed selection, which remains readable in subscribers.
The query resolves its result directly from the committed identity registry
without constructing a display enumeration vector.

With RandR versions older than 1.5, the X11 enumeration adapter exposes X screens.
Its primary identity is therefore the default X screen. It does not claim to
identify an individual primary output within that screen.
