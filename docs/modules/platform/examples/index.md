# Platform examples

Configure with `-DLADYBYTE_PLATFORM_EXAMPLES=ON`. In a single-config build,
run the binaries under `build/examples/platform/`. Multi-config generators
insert a configuration directory such as `Release`. Build targets use the
`ladybyte-platform-` prefix. See [getting started](../getting-started.md)
for full configure and build commands.

## Run a deterministic application frame

```{literalinclude} ../../../../examples/platform/headless-testing.cpp
:language: cpp
```

```{toctree}
:maxdepth: 1

hello-window
hello-application
multiple-windows
input-visualizer
event-monitor
software-rendering
headless-testing
```
