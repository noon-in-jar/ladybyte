# The Context event loop

```{module-badge} platform
```

Open windows with `Window::open(config)` to use the Context stream. A session
can collect native events before opening its first window. Each desktop poll
services the thread queue or the live display connections once, then checks
window lifetimes. Hosted backends publish from host callbacks.

## Manual consumption

```{literalinclude} ../../../../examples/platform/hello-window.cpp
:language: cpp
```

The example accepts a close request for its window. Applications can call
`resolveCloseRequest(false)` when the backend allows cancellation.

## Callback consumption

Set the consumption mode and keep each subscription alive for as long as its
callback and user data remain valid.

```cpp
using namespace ladybyte::platform;

int width = 0;
auto subscription = context.subscribeEvents(
    {.type = EventType::WindowResized, .window = window.id()},
    [](const Event &event, void *data) {
        auto &width = *static_cast<int *>(data);
        width = event.get<WindowResized>()->width;
    }, &width);

if (subscription.valid() &&
    context.setEventDispatchMode(EventDispatchMode::Callback) ==
        EventLoopResult::Succeeded) {
    if (context.pollEvents() == EventLoopResult::Succeeded)
        (void)context.dispatchEvents();
}
```

Filters match all populated fields. An empty filter matches every event.
Callbacks run in registration order. Resetting a token immediately skips
any subsequent calls to that subscriber, including within the current
batch. Registrations and events created in a callback become eligible for
the next batch. Recursive dispatch returns zero. A throwing callback is
logged and later subscribers still run. Manual dequeue is disabled in
callback mode. Peeking remains available in either mode.

## Host-managed execution

On Web, iOS and Android, keep the Context and its windows alive with the
host. Use a host frame callback to drain events, as in this sketch. Install
the callback after integrating with the host's supported canvas, scene or
activity.

```cpp
using namespace ladybyte::platform;

auto frame = scheduleFrames(context, [&context] {
    Event event;
    while (context.nextEvent(event)) {
        if (event.is<ApplicationQuitRequested>())
            return false;
        // Handle events queued by the host.
    }
    return true;
});
```

Retain the frame registration and destroy it before the Context. Inspect
`pollEvents()` in the host frame before dequeueing if the application needs
to detect collection errors. An AppKit host already running its event loop
can drain from its own frame callback or run-loop observer.

## Routing, timestamps and window state

`type(event)` derives the kind from the variant. `scope(event)` selects the
primary destination across platform, application, window and device events.
Payloads own their data, including text and file paths. Pointers returned by
`event.get<T>()` remain valid while the event and its active payload remain
alive and unchanged. Keep a copy to retain values beyond a callback.

The queue uses Core's steady clock to timestamp events at insertion when the
producer supplies no timestamp. Use `duration_cast<Nanoseconds>` for elapsed
measurements. The queue assigns increasing sequence numbers under its lock.
FIFO describes publication order across sources. Physical occurrence order
can differ across devices.

A default-opened window receives a process-local ID, with zero reserved for
an absent window. Closing unregisters the instance. Its already queued
events remain valid, including destruction notifications. Reopening assigns
a fresh ID. Dequeue and callback dispatch apply the event to the live
window's snapshot before returning or invoking subscribers. Peeking and
polling leave the snapshot untouched. Logical geometry and drawable pixels
follow the respective events, and position remains at its default until
reported.

## Queue limits and errors

The Context queue holds up to 65,536 entries with 4,096 reserved for
lifecycle and termination events, releases, cancellations, close requests,
destruction and disconnects. The queue accepts priority events in FIFO order
while capacity and storage permit. Exhausting either resource rejects the
publication and records it in the drop counter. The next collection
operation reports `Overflow`. Treat an overflow as loss of stream integrity
and handle it before relying on future input state. Context uses no
coalescing. Counters describe the session queue and include consumption by
either mode.

A wait returns immediately when an event is already queued. A zero-second
wait polls. Negative and non-finite durations fail. A native wake or
readiness signal can return success with an empty queue. A finite wait can
also return early for native activity or individual backend deadlines,
so applications that need an overall deadline should track it. Wake signals
can merge, and a wake alone publishes no event.

## Threading

Create and destroy the Context, windows and frame registrations on the
platform thread. Poll, wait, consume, register, and reset subscriptions on
that thread. A token can outlive the session and becomes invalid at
shutdown. Queue counters and explicit wake can be used from another thread
while the Context remains alive. Join such callers before destroying the
Context. Queue locks are released before subscriber calls. Windows may close
during dispatch, and their destruction events are eligible for the next
batch.

## Native sources and capabilities

Query `eventLoopCapabilities()` for loop ownership and waiting, and
`supportsEvent(type)` before relying on a given source. Traditional window
and input capabilities remain available through `Window::features()` and
the Context capability snapshot.

| Backend | Collection | Wait and wake | Global and hosted sources |
| --- | --- | --- | --- |
| Headless-only | Manual, simulated window lifecycle | Queue wait and wake | Simulated window and surface lifecycle |
| Win32 | Thread message queue | Native message wait and wake | Windowless `WM_QUIT`; activation and display changes require a window |
| AppKit | Manual or existing AppKit loop | Manual mode supports native wait; wake works in either mode | Activation and display configuration notifications without a window |
| X11 | Shared Xlib connection | Connection readiness and eventfd wake | Window and input events |
| Wayland | Shared Wayland display connection | Prepared reads and eventfd wake | Output hotplug without a window, once connected |
| Android | Native activity callbacks | Host-managed | Activity lifecycle and memory pressure with a host attachment |
| iOS | UIKit callbacks | Host-managed | Application lifecycle and memory pressure with a host attachment |
| Web | DOM callbacks | Host-managed | Visibility and display configuration with a canvas attachment |

Supported input and window events vary with live devices, negotiated
protocols and host APIs. Pen, gamepad, general device hotplug, theme, locale,
accessibility, system power, clipboard and file-open payloads currently
define normalized data contracts for future sources. See the [backend
guides](../backends/index.md) for native integration requirements.

## Compatibility

The explicit `Window::open(config, queue, id)` and `EventWaiter` APIs retain
their borrowed-queue contract. App collects native events through Context
and keeps its publisher, dispatch stages and recovery policy. Use default
open with Context consumption for applications that need the bounded,
platform-owned stream. Existing standalone callers using `Window::poll()`
still accept native close requests automatically. Call `Context::pollEvents()`
to handle close decisions from events.
