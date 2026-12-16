# Collecting Platform events

This program drains an owning event queue after opening and closing a
Headless window. It links only `ladybyte::platform`. With a desktop window,
call `poll()` before draining the queue to collect pending native events.

```{literalinclude} ../../../../examples/platform/event-monitor.cpp
:language: cpp
```
