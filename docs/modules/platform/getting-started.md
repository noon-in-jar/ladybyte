# Getting started with Platform

Use CMake **3.24 or newer** and a compiler with C++23 and a corresponding
standard library. Required library features include `std::string::contains`
and Core’s formatting support. The build requests C++23 without enforcing
a single minimum compiler release across toolchains. See [LadyByte build requirements](../../getting-started/index.md)
and the [backend setup](backends/index.md) for SDK requirements.

## Build the checkout

```sh
cmake -S . -B build/platform-doc -DBUILD_TESTING=OFF \
  -DLADYBYTE_PLATFORM_EXAMPLES=ON -DLADYBYTE_WINDOWING=OFF \
  -DLADYBYTE_MATH=OFF -DLADYBYTE_IMAGE=OFF
cmake --build build/platform-doc --config Release
```

`LADYBYTE_WINDOWING=OFF` keeps Platform and builds only its Headless backend.
Turn it on for native window creation. `LADYBYTE_CORE_ONLY=ON` omits
Platform and App entirely. Set `LADYBYTE_APP=OFF` for a Platform-only
build. UI requires App and enables it when selected. The examples option adds the programs listed in [Examples](examples/index.md).

## Use a source dependency

Put a LadyByte checkout alongside your application’s sources in `vendor/ladybyte`.

```cmake
cmake_minimum_required(VERSION 3.24)
project(my_app LANGUAGES CXX)

set(LADYBYTE_WINDOWING OFF CACHE BOOL "Enable native LadyByte windows")
add_subdirectory(vendor/ladybyte EXCLUDE_FROM_ALL)

add_executable(my_app main.cpp)
target_compile_features(my_app PRIVATE cxx_std_23)
target_link_libraries(my_app PRIVATE ladybyte::platform)
```

The cache setting chooses the backend profile before LadyByte configures its
targets. `add_subdirectory` makes LadyByte’s build targets available. Link
Platform to inherit its Core and Graphics include paths and dependencies.
For a fetched checkout, use `FetchContent_MakeAvailable` with a pinned
revision in place of `add_subdirectory`. Use the same target to link.

The installed LadyByte package exports Core, Graphics and optionally Math.
For applications that need Platform, use one of the source dependency paths.
For a consumer of the installed dependencies alone, use
`find_package(ladybyte CONFIG REQUIRED COMPONENTS core graphics)`.

## Choose an entry point

A [standalone window](examples/hello-window.md) includes `<ladybyte/platform/window.h>`,
checks `Window::open`, and polls until native close. Build it with windowing
enabled and use it in a desktop session. Put a short delay in a simple
polling demonstration to avoid spinning.

Link `ladybyte::app` for the [application example](examples/hello-application.md). It includes
`<ladybyte/app/application.h>`, calls `start()` before `open()`, checks for
a nonzero window ID and keeps subscriptions in scope. Opening attaches a
window while the first frame supplies the initial snapshot. An update or an
event listener can publish `ApplicationQuitRequested`. Check the publication
result when a rejected quit would leave the loop running. Automatic teardown
also releases resources if initialization fails.

Use the example below as `main.cpp` in the source dependency project.
`Execution::eventDriven` waits when idle and wakes for the scheduled quit.
It returns success after normal termination.

```{literalinclude} ../../../examples/platform/hello-application.cpp
:language: cpp
```

## Collect events without App

Create a `platform::Context` and an event queue, then construct the window
with `Window window{context}` and call `window.open(config, queue, id)`
with a caller-assigned ID unique within that queue. The window borrows the queue
until it closes. Keep the queue alive through teardown so it can receive the
surface and window destruction events. Move events out with `queue.take()`.
Each returned event owns its payload. The Core queue also supports concurrent
publication and optional adjacent event coalescing.

Create, poll, present, handle close requests and destroy windows on the native
UI thread. When a cancellable `WindowCloseRequested` arrives, call
`window.resolveCloseRequest(true)` to close or pass `false` to keep the window.
The queue-free `open(config)` supports a simple poll-until-close loop.
For native waits, use one `EventWaiter{context, queue}` per queue on its owner thread and keep
the queue alive until the waiter is destroyed. Hosted programs use host
callbacks through `scheduleFrames(context, callback)` and keep the returned registration alive.
