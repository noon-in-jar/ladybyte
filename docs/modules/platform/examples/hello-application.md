# Creating an application

Start a Headless application, retain the startup subscription and schedule a quit from the owner thread. The event-driven loop wakes for the scheduled deadline.

```{literalinclude} ../../../../examples/platform/hello-application.cpp
:language: cpp
```
