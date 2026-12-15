# Monitoring events from a worker

Run on a desktop or a headless desktop build. A worker publishes owned samples while the application thread monitors the queue. The worker only retains the publisher and window ID.

```{literalinclude} ../../../../examples/platform/event-monitor.cpp
:language: cpp
```
