# Public C++ API

Include `<ladybyte.h>` for the full API. See [module usage](../modules/index.md)
for ownership and linking.

## Core types

Include `<ladybyte/core/types.h>` for the aliases in `ladybyte::core`.
The fixed-width integer types are `i8`, `i16`, `i32`, `i64` and their
unsigned counterparts `u8`, `u16`, `u32`, `u64`. The floating-point
aliases `f32` and `f64` map to `float` and `double`.

`Size` is the platform size type and `Byte` represents raw storage.
`ByteView` and `MutableByteView` borrow read-only and writable storage,
respectively. The backing storage must remain valid while a view is in use.

## Core version and build metadata

```{literalinclude} ../getting-started/example/main.cpp
:language: cpp
```

Include `<ladybyte/core/version.h>` for version and build metadata.

```{doxygenstruct} ladybyte::core::Version
:members:
:undoc-members:
```

```{doxygenfunction} ladybyte::core::version
```

```{doxygenfunction} ladybyte::core::semanticVersion
```

```{doxygenstruct} ladybyte::core::BuildInfo
:members:
:undoc-members:
```

```{doxygenfunction} ladybyte::core::buildInfo
```

```{doxygenfunction} ladybyte::core::isDebugBuild
```

```{doxygenfunction} ladybyte::core::isReleaseBuild
```

## Time

Include `<ladybyte/core/time.h>` for the APIs in `ladybyte::core::time`.
Use `now()` for monotonic measurements and `wallNow()` for calendar dates
and timestamps. Duration aliases include `Nanoseconds`, `Microseconds`,
`Milliseconds` and floating-point `Seconds`.

A `Stopwatch` starts idle. Calling `start()` continues accumulating elapsed
time after `stop()`. Use `reset()` to clear and stop it or `restart()` to
clear it and start immediately.

A `Timer` starts idle with its full duration remaining. Use `start()` to
begin, `pause()` and `resume()` to suspend and continue, and `restart()` to
begin a fresh countdown. Elapsed time is capped at the timer's duration.
Timers only measure time. Application loops control frame pacing and
simulation time.

## Concurrency

Include `<ladybyte/core/concurrency.h>` for the APIs in
`ladybyte::core::concurrency`. Executors take ownership of a move-only job
and report submission errors through `core::Result<void>`.

- `InlineExecutor` runs each job immediately. A thrown exception is reported
  as `Error::JobFailed`.
- `ManualExecutor` accepts submissions from producers. Its owner calls
  `runOne()` or `runPending()` to execute jobs, and receives any exception
  the job throws.
- `ThreadPool` runs jobs on background workers. `submit()` returns a
  `Result<Task<T>>`. The task can be polled or waited on, and `get()` yields
  the result or rethrows the callable's exception. Keep exceptions from
  fire-and-forget work inside the job if they need to be reported.

Pool shutdown drains by default. `CancelPending` lets active jobs finish and
abandons queued tasks, whose `get()` reports `std::future_errc::broken_promise`.
A worker can request shutdown, while the pool owner joins the workers.
Tasks must have enough available workers for any work they wait on.

`ConcurrentQueue<T>` accepts pushes until full or closed. Closing wakes
waiting consumers and leaves queued items available to drain. Keep the queue
alive until callers have returned.

Use inline or manual execution on the browser main thread or when WebAssembly
threads are unavailable. A pool created in either context has zero workers and
reports `Error::Unavailable` on submission. Use `tryPop()` and `Task::ready()`
for polling. `waitPop()`, `Task::wait()` and `Task::get()` throw if fulfilling
the operation would require blocking on an unsupported thread. Timed task waits
poll in that context.

## Diagnostics

Include `<ladybyte/core/assert.h>` for fatal assertions and verification.
`LADYBYTE_ASSERT` and `LADYBYTE_ASSERT_MSG` evaluate their condition in debug
builds. Keep required side effects outside assertions. `LADYBYTE_VERIFY` and
`LADYBYTE_VERIFY_MSG` evaluate and validate in every build. The message
expression is evaluated only on failure.

`core::diagnostics::panic()` and failed checks report their source location
and abort. An assertion handler may report the borrowed `AssertionInfo`
before termination. Passing null to `setAssertionHandler()` restores the
stderr handler. Fatal reporting works independently of the logging API.

Include `<ladybyte/core/diagnostics/sanitizer.h>` to query the instrumentation
of the linked Core binary. `sanitizerInfo()` uses the build's configured
sanitizers and compiler-reported features. Address instrumentation covers
AddressSanitizer and HWAddressSanitizer.

Include `<ladybyte/core/diagnostics/profiler.h>` for `ProfileScope`,
`LADYBYTE_PROFILE_SCOPE(name)` and `LADYBYTE_PROFILE_FUNCTION()`. A scope
started with a sink enabled measures monotonic elapsed time and reports to
the sink registered when it ends. Callbacks run synchronously on the
emitting thread and may run concurrently. Copy any data retained after the
callback. The sink's context must outlive any in-flight call, even after
the sink is replaced or disabled.

## Utilities

Include `<ladybyte/core/utility.h>` for these APIs in `ladybyte::core`.

- `Uuid` generates version 4 UUIDs and parses hyphenated hexadecimal text in
  either case. Formatting always uses lowercase and preserves the 16 bytes.
- `HandleMap<T>` owns objects at stable addresses through a borrowed PMR
  resource. Handles are table-local. Erasure and clearing invalidate each
  affected generation, and a slot is retired when its generation wraps.
- `hashBytes()` and `hashString()` use 64-bit FNV-1a. `hashCombine()` applies
  the same algorithm to its two inputs encoded as consecutive little-endian
  64-bit values. The outputs are stable across platforms and releases for the
  same bytes, and the hashes are non-cryptographic.
- `ScopeExit` runs its callable on scope exit unless released. Cleanup
  callables must finish without throwing.

## System information

```{doxygenstruct} ladybyte::core::system::CpuInfo
:members:
:undoc-members:
```

```{doxygenstruct} ladybyte::core::system::MemoryInfo
:members:
:undoc-members:
```

```{doxygenfunction} ladybyte::core::system::cpuInfo
```

```{doxygenfunction} ladybyte::core::system::memoryInfo
```

```{doxygenfunction} ladybyte::core::io::filesystem::storageInfo
```

## Logging

See the [logging guide](../modules/logging.md) for examples.

```{doxygenenum} ladybyte::core::io::logging::LogLevel
```

```{doxygenstruct} ladybyte::core::io::logging::LogConfig
:members:
```

```{doxygenfunction} ladybyte::core::io::logging::initializeLogging
```

```{doxygenfunction} ladybyte::core::io::logging::shutdownLogging
```

```{doxygenfunction} ladybyte::core::io::logging::getLogger
```

```{doxygenfunction} ladybyte::core::io::logging::createLogger(std::string_view)
```

```{doxygenfunction} ladybyte::core::io::logging::createLogger(std::string_view, const LogConfig &)
```

```{doxygenclass} ladybyte::core::io::logging::Logger
:members:
```

## Memory management

See the [memory guide](../modules/memory.md) for usage examples.

### Sizes, alignment and byte operations

```{doxygentypedef} ladybyte::core::memory::Size
```

```{doxygenvariable} ladybyte::core::memory::DefaultAlignment
```

```{doxygenvariable} ladybyte::core::memory::KiB
```

```{doxygenvariable} ladybyte::core::memory::MiB
```

```{doxygenvariable} ladybyte::core::memory::GiB
```

```{doxygenfunction} ladybyte::core::memory::zero
```

```{doxygenfunction} ladybyte::core::memory::secureZero
```

```{doxygenfunction} ladybyte::core::memory::validAlignment
```

```{doxygenfunction} ladybyte::core::memory::checkedAdd
```

```{doxygenfunction} ladybyte::core::memory::checkedMultiply
```

```{doxygenfunction} ladybyte::core::memory::alignUp
```

```{doxygenfunction} ladybyte::core::memory::aligned
```

### Size literals

```{doxygennamespace} ladybyte::core::memory::literals
:members:
:undoc-members:
```

### Allocators

```{doxygenclass} ladybyte::core::memory::Allocator
:members:
:undoc-members:
```

```{doxygenstruct} ladybyte::core::memory::Capabilities
:members:
:undoc-members:
```

```{doxygenstruct} ladybyte::core::memory::Stats
:members:
:undoc-members:
```

```{doxygenclass} ladybyte::core::memory::System
:members:
:undoc-members:
```

```{doxygenenum} ladybyte::core::memory::Order
```

```{doxygentypedef} ladybyte::core::memory::Source
```

### Context and diagnostics

```{doxygenstruct} ladybyte::core::memory::Allocation
:members:
:undoc-members:
```

```{doxygenclass} ladybyte::core::memory::Channel
:members:
:undoc-members:
```

```{doxygenstruct} ladybyte::core::memory::Config
:members:
:undoc-members:
```

```{doxygenclass} ladybyte::core::memory::Context
:members:
:undoc-members:
```

```{doxygenstruct} ladybyte::core::memory::Profile
:members:
:undoc-members:
```

```{doxygenenum} ladybyte::core::memory::Tag
```

```{doxygenenum} ladybyte::core::memory::Event
```

```{doxygenenum} ladybyte::core::memory::Failure
```

```{doxygentypedef} ladybyte::core::memory::Reporter
```

### Ownership and views

```{doxygenstruct} ladybyte::core::memory::Destroy
:members:
:undoc-members:
```

```{doxygenclass} ladybyte::core::memory::Intrusive
:members:
:undoc-members:
```

```{doxygenclass} ladybyte::core::memory::Resources
```

`Resources<T>` accepts a LadyByte allocator and exposes the operations of
`core::HandleMap<T>` for creating, looking up and erasing resources.

```{doxygenclass} ladybyte::core::memory::Temporary
:members:
:undoc-members:
```

```{doxygentypedef} ladybyte::core::memory::View
```

```{doxygentypedef} ladybyte::core::memory::ConstView
```

```{doxygentypedef} ladybyte::core::memory::Buffer
```

```{doxygentypedef} ladybyte::core::memory::Weak
```

```{doxygentypedef} ladybyte::core::memory::Unique
```

```{doxygenfunction} ladybyte::core::memory::makeUnique
```

```{doxygenfunction} ladybyte::core::memory::makeShared
```

### Virtual memory pages

```{doxygenstruct} ladybyte::core::memory::PageInfo
:members:
:undoc-members:
```

```{doxygenclass} ladybyte::core::memory::Pages
:members:
:undoc-members:
```

```{doxygenenum} ladybyte::core::memory::Access
```

```{doxygenfunction} ladybyte::core::memory::pageInfo
```

### Storage

```{doxygenclass} ladybyte::core::memory::Arena
:members:
:undoc-members:
```

```{doxygenclass} ladybyte::core::memory::Frame
:members:
:undoc-members:
```

```{doxygenclass} ladybyte::core::memory::Pool
:members:
:undoc-members:
```

```{doxygenclass} ladybyte::core::memory::Stack
:members:
:undoc-members:
```

```{doxygenfunction} ladybyte::core::memory::scratch
```

(events-and-application-loops)=
## Events and application loops

See the [Core event guide](../modules/events.md) for generic routing and threading.

```{doxygenstruct} ladybyte::core::events::Event
:members:
:undoc-members:
```

```{doxygenstruct} ladybyte::core::events::EventMetadata
:members:
:undoc-members:
```

```{doxygenenum} ladybyte::core::events::Publication
```

```{doxygenstruct} ladybyte::core::events::QueueStats
:members:
:undoc-members:
```

```{doxygenstruct} ladybyte::core::events::WakeTarget
:members:
:undoc-members:
```

```{doxygenclass} ladybyte::core::events::EventQueue
:members:
```

```{doxygenclass} ladybyte::core::events::DispatchContext
:members:
```

```{doxygenclass} ladybyte::core::events::Subscription
:members:
```

```{doxygenclass} ladybyte::core::events::Dispatcher
:members:
```

```{doxygenclass} ladybyte::core::events::Signal
:members:
```

See the [Platform API reference](../modules/platform/api/index.md) for native payloads,
application lifecycle, windows and input snapshots.

## Software presentation

```{literalinclude} ../../examples/platform/software-rendering.cpp
:language: cpp
```

See [Platform presentation](../modules/platform/api/presentation.md) for software buffers and submission results.

## Windowing

```{literalinclude} ../../examples/platform/hello-window.cpp
:language: cpp
```

See [Platform windowing](../modules/platform/api/window.md) for the window and backend types.

(text-api)=
## Typography

```cpp
#include <iostream>
#include <ladybyte/text.h>

int main() {
    ladybyte::text::TextStyle style;
    style.font.family = "Lato, sans";
    style.font.size = 18;
    style.wrap = true;

    const ladybyte::text::TextLayout title("Hello, LadyByte", style, 160);
    std::cout << title.metrics().width << '\n';
}
```

```{doxygennamespace} ladybyte::text
:members:
```

(canvas-api)=
## Canvas

```{literalinclude} ../../examples/canvas/offscreen/main.cpp
:language: cpp
```

```{doxygennamespace} ladybyte::canvas
:members:
```

(ui-api)=
## User interface

```{literalinclude} ../../examples/hello-ui/main.cpp
:language: cpp
```

```{doxygennamespace} ladybyte::ui
:members:
```

## Images

This example decodes a file and saves it with explicit PNG encoding.

```cpp
#include <iostream>
#include <ladybyte/image.h>

int main() {
    using namespace ladybyte::image;
    const auto decoded = ImageDecoder::load("input.png");
    if (!decoded) {
        std::cerr << to_string(decoded.error()) << '\n';
        return 1;
    }
    const auto saved = ImageEncoder::save(
        "output.png", decoded->view(), {.format = ImageFormat::Png});
    if (!saved) {
        std::cerr << to_string(saved.error()) << '\n';
        return 2;
    }
}
```

Include `<ladybyte/image.h>` and link `ladybyte::image`.

```{doxygennamespace} ladybyte::image
:members:
```
