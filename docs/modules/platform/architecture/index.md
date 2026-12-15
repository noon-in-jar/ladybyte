# Platform architecture

Platform translates the native host into C++ windows, events and CPU
frame submission. The diagrams describe current implementation paths.
Public contracts are documented in the [reference](../api/index.md).

## Walk through a frame without a display

```{literalinclude} ../../../../examples/platform/headless-testing.cpp
:language: cpp
```

```{toctree}
:maxdepth: 1

native-abstraction
event-pipeline
state-management
surface-lifetime
```
