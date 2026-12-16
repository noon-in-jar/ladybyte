# Native waits and host callbacks

Header `<ladybyte/platform/execution.h>`. Use `EventWaiter` on the window
owner thread with a queue that outlives the waiter. The queue can wake the
waiter when a producer publishes an event.

```{doxygenclass} ladybyte::platform::EventWaiter
:members:
```

On a hosted backend, retain the registration while callbacks should run.
Releasing it cancels future callbacks.

```{doxygenstruct} ladybyte::platform::FrameDriver
:members:
```

```{doxygenfunction} ladybyte::platform::scheduleFrames
```
