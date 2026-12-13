# Public C++ API

Include `<ladybyte.h>` for the full API. See [module usage](../modules/index.md)
for ownership and linking.

## Core version

```{doxygenfunction} ladybyte::core::version
```

## System information

```{doxygenstruct} ladybyte::core::BuildInfo
:members:
:undoc-members:
```

```{doxygenstruct} ladybyte::core::CpuInfo
:members:
:undoc-members:
```

```{doxygenstruct} ladybyte::core::MemoryInfo
:members:
:undoc-members:
```

```{doxygenfunction} ladybyte::core::buildInfo
```

```{doxygenfunction} ladybyte::core::cpuInfo
```

```{doxygenfunction} ladybyte::core::memoryInfo
```

```{doxygenfunction} ladybyte::core::storageInfo
```

## Logging

See the [logging guide](../modules/logging.md) for examples.

```{doxygenenum} ladybyte::core::LogLevel
```

```{doxygenstruct} ladybyte::core::LogConfig
:members:
```

```{doxygenfunction} ladybyte::core::initializeLogging
```

```{doxygenfunction} ladybyte::core::shutdownLogging
```

```{doxygenfunction} ladybyte::core::getLogger
```

```{doxygenfunction} ladybyte::core::createLogger(std::string_view)
```

```{doxygenfunction} ladybyte::core::createLogger(std::string_view, const LogConfig &)
```

```{doxygenclass} ladybyte::core::Logger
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

```{doxygenstruct} ladybyte::core::Event
:members:
:undoc-members:
```

```{doxygenfunction} ladybyte::core::eventTime
```

```{doxygenenum} ladybyte::core::Publication
```

```{doxygenstruct} ladybyte::core::QueueStats
:members:
:undoc-members:
```

```{doxygenstruct} ladybyte::core::WakeTarget
:members:
:undoc-members:
```

```{doxygenclass} ladybyte::core::EventQueue
:members:
```

```{doxygenenum} ladybyte::core::Stage
```

```{doxygenstruct} ladybyte::core::Filter
:members:
:undoc-members:
```

```{doxygenclass} ladybyte::core::DispatchContext
:members:
```

```{doxygenclass} ladybyte::core::Subscription
:members:
```

```{doxygenclass} ladybyte::core::Dispatcher
:members:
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
