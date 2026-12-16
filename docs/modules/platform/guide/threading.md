# UI thread and worker publication

Construct, use and destroy the platform context and its borrowers on the
main UI thread.
Use that thread for subscriptions, snapshots, window actions and scheduling.
Some wrong-thread calls log or fail, and direct accessors assume the owner
thread. Hosted frame callbacks must return on the owning host thread.

Obtain a copy of `publisher()` before starting workers. Workers can publish
owned events and call `wake()`, including while the owner waits. Queue locks
guard publication, while listener execution occurs on the owner thread.
After shutdown retained queues report `Publication::Closed`. Join or otherwise
coordinate workers that use application-owned resources. See the [worker
example](../examples/event-monitor.md) and [thread diagram](../architecture/event-pipeline.md).

## Publish from a worker thread

```{literalinclude} ../../../../examples/platform/event-monitor.cpp
:language: cpp
```
