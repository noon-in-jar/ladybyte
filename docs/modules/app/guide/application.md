# Application ownership

Include `<ladybyte/app/application.h>` and link `ladybyte::app`.
Construct on the main UI thread. Call `start()` before opening windows,
or let `run()` start an application whose windows will open in a startup
callback. Check `open()` for zero and handle failure before starting a loop.

Application owns its windows, snapshots, dispatcher and frame driver. Its
shared publisher can outlive it. `close(id)` releases a window immediately,
while its snapshot remains until destruction routes. The application can
continue with zero windows. Use a last-window policy to request quit when
that fits your program. `stats()` copies total routed events, including
synthetic recovery, plus the latest event’s latency and routing duration.

See [lifecycle](lifecycle.md), [execution](execution.md), [input routing](../../platform/guide/events.md),
[redraw](scheduling.md) and [the Application reference](../api/application.md).

## Own a window and shut down cleanly

```{literalinclude} ../../../../examples/platform/hello-application.cpp
:language: cpp
```
