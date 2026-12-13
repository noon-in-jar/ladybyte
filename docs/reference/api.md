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
:members:
:undoc-members:
```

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

## Events and application loops

See the [event guide](../modules/events.md) for routing and threading examples.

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

```{doxygenenum} ladybyte::app::Stage
```

```{doxygenstruct} ladybyte::app::Filter
:members:
:undoc-members:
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

```{doxygenstruct} ladybyte::app::EventMetadata
:members:
:undoc-members:
```

```{doxygenstruct} ladybyte::app::Buttons
:members:
:undoc-members:
```

```{doxygenstruct} ladybyte::app::InputState
:members:
:undoc-members:
```

```{doxygenclass} ladybyte::app::Input
:members:
```

```{doxygenenum} ladybyte::app::Lifecycle
```

```{doxygenenum} ladybyte::app::Execution
```

```{doxygenstruct} ladybyte::app::WindowState
:members:
:undoc-members:
```

```{doxygenstruct} ladybyte::app::DispatchStats
:members:
:undoc-members:
```

```{doxygenclass} ladybyte::app::Application
:members:
```

```{doxygenstruct} ladybyte::app::PlatformCapabilities
:members:
:undoc-members:
```

```{doxygenfunction} ladybyte::app::capabilities
```

## Software presentation

```{doxygenenum} ladybyte::app::PixelFormat
```

```{doxygenstruct} ladybyte::app::PixelBuffer
:members:
```

```{doxygenenum} ladybyte::app::Presentation
```

## Windowing

```{doxygenclass} ladybyte::app::Window
:members:
:undoc-members:
```

```{doxygenstruct} ladybyte::app::WindowConfig
:members:
:undoc-members:
```

```{doxygenenum} ladybyte::app::WindowBackend
```

(text-api)=
## Typography

```{doxygennamespace} ladybyte::text
:members:
```

(ui-api)=
## User interface

```{doxygennamespace} ladybyte::ui
:members:
```
