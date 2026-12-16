# Events and application loops

Core owns generic queues, dispatchers and signals. Link `ladybyte::core` and
include `<ladybyte/core/events.h>`. For window events, input and application
execution see [Platform events](platform/guide/events.md) and
[Application ownership](platform/guide/application.md).

## A desktop application

See the [managed window example](platform/examples/multiple-windows.md) for
subscriptions, native close cancellation and orderly quit.

## Core events and signals

```cpp
#include <ladybyte/core/events.h>
#include <string>

namespace events = ladybyte::core::events;
using Progress = events::Event<std::variant<int, std::string>>;

events::EventQueue<Progress> queue;
events::Dispatcher<Progress> dispatcher;
auto listener = dispatcher.subscribe<int>([](int percent) { /* update progress */ });
queue.publish({42});
if (auto event = queue.pop())
    dispatcher.dispatch(*event);
```

An event owns its payload and metadata. Use `get<T>()` or `is<T>()` to
inspect a plain payload or a variant alternative. `subscribeAll()` receives
the full event and the dispatch context. Lower dispatch priorities run first,
and subscriptions can provide a predicate to filter events.

The queue fills in a default timestamp with the monotonic clock and assigns
sequence numbers in publication order when the metadata exposes those fields.
A successful merge uses the newest sequence.

A capacity of zero allows unlimited growth. An optional coalescer receives the
last queued event and the incoming event under the queue lock. It can update
the incoming event and return true to replace the tail. Queue entries and
batches from `take()` use the supplied PMR resource, which must outlive both.
Use a thread-safe resource if queue operations overlap with batch destruction.
`publish()` returns `Published`, `Merged`, `Full`, `Closed` or `NoMemory`.
Allocating a payload before publishing or allocating a batch can still throw.

`Signal<Args...>` runs connected callbacks synchronously in registration
order. Keep the connection returned by `connect()` alive, or call
`disconnectAll()` to deactivate every connection. Dispatch and signal
operations run on their owning thread. Queue producers can run concurrently.

## Platform publication and routing

See [Platform events](platform/guide/events.md) and the [queue reference](platform/api/events/queue.md).

## Routing and input

See [dispatch and close policy](platform/guide/event-dispatching.md) and
[Platform input snapshots](platform/api/input.md).

## Scheduling and threads

See [deferred work](platform/guide/scheduling.md) and [thread ownership](platform/guide/threading.md).

## Backend coverage

See the [Platform compatibility and testing tables](platform/compatibility.md).

## Extending and testing

See [Platform architecture](platform/architecture/index.md) and the [modular documentation guide](../contributing/module-documentation.md).
