# Platform context

Include `<ladybyte/platform/context.h>` or `<ladybyte/platform.h>`.
Create a `ladybyte::platform::Context` before constructing an App, opening a
standalone window or registering native waits or frame callbacks.

Only one context can initialize per process at a time. Check
`is_initialized()` to detect startup failure, including when another context
holds the platform session. Once the active context is destroyed, a new one
can initialize.

On platforms with a prescribed main thread, create the context on that thread.
Other backends use the context's construction thread. Use `is_main_thread()`
to check thread affinity. Destroy windows, waiters, frame registrations and
applications before destroying the context, on the same thread. AppKit and
host-provided application objects follow their OS or host lifetime.

```{doxygenclass} ladybyte::platform::Context
:members:
```
