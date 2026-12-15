# Application lifecycle

`Application::lifecycle()` reports the owner-thread phase. Application
activation, foreground visibility, window focus and surface availability
can change independently.

| Starting phase | Operation or event | Result |
| --- | --- | --- |
| Uninitialized | `start()` | Initializing, startup is queued |
| Initializing | Dispatch `ApplicationStarted` | Running |
| Running | Dispatch `ApplicationSuspended` | Suspended |
| Suspended | Dispatch `ApplicationResumed` | Running with timing reset |
| Initializing, running or suspended | Route quit or observe a closed queue | Stopping and final drain |
| Any live phase | `shutdown()` | Immediate teardown and termination |
| Stopping | Final drain completes | Terminated |

Open windows after startup is queued and before stopping. Frames can pump
and route during suspension. Updates and managed presentation require
running. Deferred work may execute while suspended. Invalid startup,
suspend and resume events are ignored. A failed startup publication can
leave initialization pending. Treat a false startup result as failure.

Publish `ApplicationQuitRequested` for orderly shutdown. The current batch
continues, windows close, the queue closes, and final pending events route.
Immediate shutdown clears callbacks, work and snapshots. Destroy the
Application after its callbacks have unwound. A terminated instance cannot
restart. See [state diagrams](../architecture/state-management.md).

## Request orderly termination

From the application thread or a worker with a retained queue, publish a quit request.

```cpp
using namespace ladybyte::app;
const auto result = app.publisher()->publish({ApplicationQuitRequested{}});
if (result != Publication::Published)
    std::cerr << "Could not enqueue quit\n";
```
