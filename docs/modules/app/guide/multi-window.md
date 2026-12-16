# Multiple windows

Open windows on one Application to share scheduling and routing. Each
successful open returns a nonzero application-local ID. Filter subscriptions
by ID and allocate drawing state by both ID and surface generation.

Close one window without stopping the others. If a window closes inside a
callback, its destruction events usually arrive in a later batch. Immediate
shutdown can clear them. If a tool owns separate document and utility
windows, track the document windows when deciding whether to quit.

Support varies by backend and native host resource. See the [complete
example](../../platform/examples/multiple-windows.md) and [ownership diagram](../../platform/architecture/native-abstraction.md).

## Open two windows and handle close requests

```{literalinclude} ../../../../examples/platform/multiple-windows.cpp
:language: cpp
```
