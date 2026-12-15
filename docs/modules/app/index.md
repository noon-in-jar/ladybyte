# App

Link `ladybyte::app` and include `<ladybyte/app.h>` or
`<ladybyte/app/application.h>`. App owns application lifecycle, window
management, input state, dispatch, frame timing and scheduled work.

```text
UI → App → Platform → Core + Graphics
```

Platform collects and normalizes native events. App drains the queue,
synchronizes window and input state, routes events through the filter,
UI, application and game stages, and applies the close decision. App
also routes synthetic recovery events after the event that triggered them.

Create a `ladybyte::platform::Context` on the UI thread and pass it to
`Application`. Keep the context alive until after the application is destroyed. Worker threads can
publish owned events through a copy of `publisher()`. Use continuous
execution for frame updates, event-driven execution for interruptible idle
waits, and hosted execution for Android, iOS and Web host callbacks. The
no-argument `run()` runs continuously and returns a process exit status.

```{literalinclude} ../../../examples/platform/hello-application.cpp
:language: cpp
```

## Migrate a source build

| Use | Header | Target |
| --- | --- | --- |
| Standalone windows | `ladybyte/platform/window.h` | `ladybyte::platform` |
| Native payloads and event queue | `ladybyte/platform/events.h` | `ladybyte::platform` |
| Application orchestration | `ladybyte/app/application.h` | `ladybyte::app` |
| Dispatch stages and filters | `ladybyte/app/dispatcher.h` | `ladybyte::app` |

If your application linked `ladybyte::platform` for App APIs, switch to
`ladybyte::app`. The old `ladybyte/app/window.h` and `ladybyte/app/events.h`
headers remain available through App and alias the relocated names.
Recompile clients because the Platform namespace changes compiled symbols.

```{toctree}
:maxdepth: 1

guide/application
guide/lifecycle
guide/execution
guide/multi-window
guide/window-state
guide/event-dispatching
guide/scheduling
architecture/state-management
api/application
api/lifecycle
api/execution
api/window-state
api/input
api/events/dispatcher
```
