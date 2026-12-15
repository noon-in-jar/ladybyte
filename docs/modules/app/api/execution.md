# Execution

```{container} api-symbol-header
App · `ladybyte::app` · link `ladybyte::app`
```

Execution selects who drives frames. See [loop selection](../guide/execution.md).

## `Execution`

Header `<ladybyte/app/application.h>`.

```{doxygenenum} ladybyte::app::Execution
```

## Choose event-driven execution

With an initialized desktop or Headless Application, let the loop wait until input or work is available.

```cpp
return app.run(ladybyte::app::Execution::eventDriven) ? 0 : 1;
```
