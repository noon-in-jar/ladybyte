# Dispatcher

```{container} api-symbol-header
App · `ladybyte::app` · link `ladybyte::app`
```

App uses the [Core dispatcher and handles](../../../events.md). Callbacks receive the Core dispatch context. See {ref}`Core event declarations <events-and-application-loops>` for details.

A typed callback accepts the payload by const reference, optionally followed
by `DispatchContext &`. Use the default `Event` template argument when you
need the envelope, including window and device metadata. The dispatcher owns
the callable while registered; captures by reference must outlive usage.

## `Dispatcher`

Header `<ladybyte/app/dispatcher.h>`.

```{doxygenclass} ladybyte::app::Dispatcher
:members:
```

## `Filter`

Header `<ladybyte/app/dispatcher.h>`.

```{doxygenstruct} ladybyte::app::Filter
:members:
```

## `Stage`

Header `<ladybyte/app/dispatcher.h>`.

```{doxygenenum} ladybyte::app::Stage
```

## Filter by window and stop propagation

With an Application and a valid window ID, keep the subscription in scope while processing frames.

```cpp
using namespace ladybyte::app;
auto guard = app.events().subscribe<KeyPressed>(
    [](const KeyPressed &key, DispatchContext &ctx) {
        if (key.physical == 41) {
            ctx.markHandled();
            ctx.stopPropagation();
        }
    },
    {.stage = Stage::Filter, .window = id});
```
