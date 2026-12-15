# Ladybyte — Architecture and Naming Conventions

> Architecture reference for the Ladybyte application framework and game engine.

**Status:** Proposed architecture, pending incremental adoption. Existing implementation may differ from this document during the restructuring process.

## 1. Purpose

Ladybyte is a modular C++ framework for building cross-platform native applications and 2D and 3D games. It provides reusable foundation libraries, native operating system integration, CPU-based application rendering, and an independent GPU-based game rendering stack.

The architecture is intended to support Windows, macOS, Linux, Android, iOS, and Web. Platform support is a development goal, not a claim that every backend is currently implemented.

### 1.1 Architectural principles

- **Modularity:** each library has a clearly defined responsibility and can be consumed independently of unrelated features.
- **Native integration:** use operating system and browser facilities through platform-specific backends.
- **Dependency isolation:** third-party implementation types must not leak into public Ladybyte APIs.
- **Explicit ownership:** every resource, subsystem, public type, and external dependency has a clear owner.
- **Separation of rendering paths:** application rendering must not require a GPU game renderer; game rendering must not require the application widget toolkit.
- **Portability:** platform-specific implementation details remain behind portable interfaces. Unsupported capabilities are reported explicitly.
- **Testability:** modules can be tested independently, with headless implementations where appropriate.
- **Simplicity:** introduce abstractions and modules when there is a concrete responsibility to isolate. Do not create speculative empty modules.

In this document, **must** denotes a required convention and **should** denotes a preferred default that may be changed with documented justification.

## 2. Repository layout

```text
ladybyte/
├── .github/                 # CI/CD, issue templates, repository automation
├── branding/                # Logos and visual identity
├── cmake/                   # Shared build infrastructure
├── docs/                    # Ladybook documentation
├── examples/                # Runnable demonstrations
├── modules/                 # Public libraries and their implementations
├── scripts/                 # Development and maintenance automation
├── tests/                   # Automated correctness and integration tests
├── benchmarks/              # Performance measurements
├── tools/                   # Developer and asset-processing tools
├── ARCHITECTURE.md
├── CMakeLists.txt
├── CMakePresets.json
├── CONTRIBUTING.md
├── LICENSE
├── README.md
├── .clang-format
├── .clang-tidy
└── .gitignore
```

This is the target organization. Directories without an immediate purpose need not exist yet. Build output, downloaded dependencies, local caches, IDE state, and generated binaries must not be committed unless explicitly required and documented.

## 3. Architectural layers

```mermaid
flowchart TD
    Products[Applications and games]
    subgraph Framework[Application framework]
        UI[UI]
        Canvas[Canvas]
        Text[Text]
        Image[Image]
    end
    subgraph Engine[Game engine — planned]
        R2D[Render2D]
        R3D[Render3D]
        Scene[Scene]
        Physics[Physics]
        Audio[Audio]
        Assets[Assets]
        Scripting[Scripting]
        GPU[GPU]
    end
    subgraph Runtime[Shared native runtime]
        App[App]
        Platform[Platform]
    end
    subgraph Foundation[Shared foundation]
        Graphics[Graphics]
        Math[Math]
        Core[Core]
    end
    Products --> Framework
    Products --> Engine
    Products --> App
    Framework --> Foundation
    Engine --> Foundation
    Engine --> Runtime
    Framework --> Runtime
    Runtime --> Foundation
```

Arrows indicate allowed dependency direction between groups, not mandatory links between every module. The module-level dependency rules below are authoritative.

### 3.1 Module ownership

| Module | Responsibility | Scope |
| --- | --- | --- |
| `core` | Memory, diagnostics, generic events, system information, I/O, time, threading, foundational utilities | Foundation |
| `math` | Vectors, matrices, transforms, geometry, numerical utilities | Foundation |
| `graphics` | Colors, pixel formats, pixel buffers and shared graphics data types | Foundation |
| `platform` | Native window handles, display enumeration, event collection, clipboard and native presentation surfaces | Shared runtime |
| `app` | Application lifecycle, event routing, window management, input state and run-loop orchestration | Shared runtime |
| `text` | Font discovery, font selection, shaping, text measurement and layout | Application / reusable service |
| `image` | Image decoding, encoding and image processing | Application / reusable service |
| `canvas` | CPU rasterization, paths, brushes, clipping, compositing and drawing | Application / reusable service |
| `ui` | Widgets, layout, styling, focus, hit testing and UI event routing | Application framework |
| `gpu` | GPU device, command submission, resources, swapchains and graphics API abstraction | Planned game engine |
| `render2d` | Sprites, batching, cameras and 2D rendering | Planned game engine |
| `render3d` | Mesh rendering, materials, lighting, cameras and 3D rendering | Planned game engine |
| `scene` | Scene hierarchy and entity/component management | Planned game engine |
| `physics` | Simulation, collisions and physical queries | Planned game engine |
| `audio` | Audio devices, playback, mixing and spatial audio | Planned game engine |
| `assets` | Asset identity, loading, caching and lifecycle | Planned shared game service |
| `scripting` | Script runtime and bindings | Planned game engine |

A module is a logical build unit, not necessarily a compiled library. Header-only modules may use CMake `INTERFACE` targets. The planned game modules are not implementation commitments or requirements for the current refactor.

### 3.2 Dependency rules

The following table defines the initial permitted Ladybyte dependencies for the current restructuring scope. Entries describe allowed direct dependencies; a module need only link those it actually uses.

| Module | Permitted direct Ladybyte dependencies |
| --- | --- |
| `core` | None |
| `math` | `core` permitted. No current dependency. |
| `graphics` | Optional Math geometry conversions |
| `platform` | `core`, `math`, `graphics` |
| `app` | `core`, `math`, `graphics`, `platform` |
| `text` | `core`, `math`, `graphics` |
| `image` | `core`, `math`, `graphics` |
| `canvas` | `core`, `math`, `graphics`, `image`, `text` |
| `ui` | `core`, `math`, `graphics`, `app`, `text`, `image`, `canvas` |

The dependency graph must remain acyclic. A lower-level module must never depend on a higher-level module. Cross-module dependencies must be declared in CMake, even when they are already available transitively.

Future game modules must follow the same direction. For example, `gpu` may depend on `platform` for native surface integration, while `render2d` and `render3d` may depend on `gpu`. Scene and physics must not require a renderer merely to operate. Exact game-module dependency contracts will be defined when those modules are introduced.

Neither `ui` nor `canvas` may depend on `gpu`, `render2d`, or `render3d`. Game rendering must not require `ui` or `canvas`. Shared services such as `text` and `image` may be explicitly used by either rendering path.

### 3.3 Shared type ownership

- Generic event queues and dispatch primitives belong to `core`; window and native input event contracts belong to `platform`; application routing and input state belong to `app`; widget events belong to `ui`.
- `ladybyte::graphics` defines color, pixel storage, transfer function, alpha, origin, and borrowed pixel buffers. The target is usable through `find_package(ladybyte REQUIRED COMPONENTS graphics)` or directly when building from source.
- `graphics::Color` holds straight RGBA in the range [0, 1]. Pixel formats specify component storage and order. Alpha mode and color space describe the samples independently of their storage.
- Pixel buffers borrow bytes. The caller keeps storage alive and stationary for the lifetime of every view. Stride is a positive byte distance between row starts. Buffer data and stride must align to the component byte width. The last row may omit trailing padding.
- Stored coordinates start at the declared left corner. X increases to the right, and Y increases in storage order, down for `TopLeft` and up for `BottomLeft`. Changing the origin metadata does not rearrange bytes.
- Image owns image allocations and adds channel interpretation and codec metadata. Image views expose the common buffer. The window frame adapter retains the native-endian packed ARGB and straight RGBA presentation encodings and the window API's full-row padding requirement.
- Platform and UI share double-precision geometry with named fields. UI rectangles use a top-left origin and exclude the right and bottom edges from hit testing. The optional `ladybyte/graphics/math.h` header converts these field-based types to Math vectors and homogeneous matrices.
- Mathematical geometry belongs to `math`; UI-specific layout constraints and styling belong to `ui`.
- Font metadata and shaped text belong to `text`; image decoding belongs to `image`; painting and raster surfaces belong to `canvas`.
- Native presentation handles belong to `platform`; CPU drawing surfaces belong to `canvas`; GPU textures and swapchains belong to `gpu`.

Shared data contracts must document ownership, lifetime, coordinate units, pixel layout, stride, alpha representation, and color space where applicable. Do not move unrelated utilities into `core` merely to break a dependency cycle.

## 4. Standard module structure

Every module follows the same public/private separation. For example:

```text
modules/ui/
├── CMakeLists.txt
├── include/
│   └── ladybyte/
│       ├── ui.h                  # Umbrella header
│       └── ui/
│           ├── widget.h
│           ├── widgets/
│           │   ├── button.h
│           │   └── label.h
│           └── layouts/
│               └── layout.h
└── src/
    ├── widget.cpp
    ├── widgets/
    │   ├── button.cpp
    │   └── label.cpp
    ├── layouts/
    │   └── layout.cpp
    └── internal/
        └── widget_state.h
```

Public headers live under `include/ladybyte/`. Each module should expose an umbrella header at `include/ladybyte/<module>.h` and focused headers at `include/ladybyte/<module>/...`. Consumers may choose either the umbrella or a specific header.

Implementation files and private headers live under `src/`. Private headers may be placed next to their implementation or in `src/internal/` when shared within the module. Another module must not include them. If a shared internal contract is unavoidable, define a dedicated non-public interface target and document its consumers.

Subdirectories should group cohesive responsibilities, and source paths should generally mirror public header paths. Split files when they acquire unrelated responsibilities, not merely when they exceed an arbitrary line count. Avoid generic dumping-ground names such as `utils.cpp`, `common.h`, and `manager.cpp` unless their scope is genuinely well-defined.

### 4.1 Core layout

```text
modules/core/
├── CMakeLists.txt
├── include/ladybyte/
│   ├── core.h
│   └── core/
│       ├── config.h, export.h, version.h
│       ├── diagnostics.h, diagnostics/
│       ├── events.h, events/
│       ├── memory.h, memory/
│       ├── system.h, system/
│       ├── logging.h                  # Transitional forwarding header
│       ├── io.h
│       └── io/
│           ├── filesystem.h, filesystem/
│           └── logging.h, logging/
└── src/
    ├── version.cpp
    ├── diagnostics/
    ├── memory/
    ├── system/
    └── io/
        ├── filesystem/
        └── logging/
```

Core builds a single static archive through `ladybyte::core`. Use
`LADYBYTE_CORE_ONLY=ON` to configure the project without other modules.
`config.h` describes build-time feature values, `export.h` owns linkage and
symbol visibility macros, and `version.h` declares the compiled version query.

The canonical namespaces are `ladybyte::core::memory`, `::diagnostics`,
`::events`, `::system`, `::io::logging` and `::io::filesystem`, all
relative to `ladybyte::core`. System owns CPU, memory and toolchain queries.
I/O owns logging and filesystem capacity queries. Core currently has no
separate console, streams, time or threading API.

Use the Core umbrella, a subsystem umbrella, or a focused public header.
For example, include `<ladybyte/core/io/logging.h>` or
`<ladybyte/core/io/logging/logger.h>`. Public headers must compile on their
own. Implementation headers belong under `src/`. Only Core's logging
implementation includes spdlog headers.

Memory can report fatal failures through diagnostics, which writes directly
to standard error without formatting, allocating or acquiring a logger.
Low-level filesystem operations are independent of logging. Core event
queues use a configurable PMR resource and report rejected publications
through results and queue statistics. Platform defines its native event
variant, routing metadata, and coalescing rules in the App API. Core has no
dependency on another Ladybyte module.

See the [Ladybook migration notes](docs/modules/index.md#core-migration)
for the previous spellings and include paths.

### 4.2 Math layout

Math exposes `<ladybyte/math.h>` and focused headers under
`<ladybyte/math/>` in the `ladybyte::math` namespace. The `ladybyte::math`
CMake target and installed `math` component can be consumed independently.
Its GLM 1.0.3 dependency is header-only and confined to implementation
translation units. Public vectors, matrices, quaternions, transforms, and
geometry own their data. Matrix-valued composition preserves shear.

See [Ladybook Mathematics](docs/modules/math.md) for indexing, coordinates,
rotation order, precision, and checked-operation contracts.

## 5. Native platform architecture

```text
modules/platform/
├── CMakeLists.txt
├── include/ladybyte/
│   ├── platform.h
│   └── platform/
│       ├── window.h
│       ├── display.h
│       ├── surface.h
│       ├── events.h
│       └── capabilities.h
└── src/
    ├── common/
    ├── internal/
    └── backends/
        ├── headless/
        ├── windows/
        ├── macos/
        ├── linux/
        │   ├── wayland/
        │   └── x11/
        ├── android/
        ├── ios/
        └── web/
```

| Platform | Intended native integration |
| --- | --- |
| Windows | Win32 |
| macOS | AppKit |
| Linux | Wayland and X11 |
| Android | Android platform APIs and native interfaces |
| iOS | UIKit and native platform interfaces |
| Web | Browser APIs through the selected WebAssembly toolchain |
| Headless | Test and non-interactive backend |

These are intended backend boundaries, not a statement of current implementation coverage. Each implemented backend should have a local `CMakeLists.txt` and may have private support headers. Backends must not depend on one another except through documented shared infrastructure.

The portable platform interface must not expose OS-specific headers as ordinary dependencies. Native handles may be exposed through explicit interoperability APIs with documented type, lifetime, and availability contracts.

Platform collects native events and provides low-level window and presentation services. App owns lifecycle coordination, event routing, scheduling, and higher-level window management. UI owns widget focus, hit testing, and propagation within the widget tree.

The application abstraction must accommodate both framework-driven and host-driven event loops. Mobile and browser backends must not be forced into a blocking desktop-style loop. Thread affinity and lifecycle requirements must be documented for each platform capability.

## 6. Rendering architecture

### 6.1 Application rendering

The application framework uses a CPU rasterization path independent of the game GPU abstraction. Native windowing refers to operating system integration; Ladybyte widgets are custom-rendered rather than necessarily OS-provided controls.

```mermaid
flowchart LR
    UI[Widget tree] --> Canvas[Canvas / CPU painter]
    Text[Text layout and shaping] --> Canvas
    Image[Decoded images] --> Canvas
    Canvas --> Pixels[Shared pixel buffer]
    Pixels --> Platform[Native presentation]
```

| Service | Initial implementation choice |
| --- | --- |
| Text layout and shaping | Pango and HarfBuzz |
| CPU drawing | Cairo |
| Image codecs and pixel processing | Standalone Image module |
| Widgets and layout | Ladybyte |
| Native presentation | Platform-specific backend |

Canvas uses Cairo for rasterization and the Image module for codecs and pixel conversion. Canvas links Graphics, Image and Text. UI adapts its shared pixel buffers for native presentation. Font discovery and platform-specific font integration must be encapsulated within the Text module. Pango/HarfBuzz/Cairo dependencies may vary by target and must be validated for each supported toolchain.

### 6.2 Game rendering

GPU resource management and submission belong to the future GPU module. Render2D and Render3D build on its public abstractions, rather than directly coupling to OS windowing code or each other's internals. The game loop, scene updates and physics simulation must not depend on a particular graphics API.

The GPU backend selection, shader pipeline, scripting language and ECS implementation are deliberately unspecified until their corresponding architectural decisions are made.

## 7. Naming conventions

Use the following conventions for new code and for existing code migrated as part of the restructuring. Examples are illustrative, not assertions about existing symbols.

| Element | Convention | Example |
| --- | --- | --- |
| Module / directory | `snake_case` (prefer a single lowercase word) | `render2d`, `event_queue` |
| CMake library target | `ladybyte-<module>` | `ladybyte-text` |
| CMake alias / exported target | `ladybyte::<module>` | `ladybyte::text` |
| CMake variable / option | `UPPER_SNAKE_CASE` with `LADYBYTE_` prefix | `LADYBYTE_BUILD_UI` |
| CMake function | `snake_case` with `ladybyte_` prefix | `ladybyte_add_module` |
| CMake script | `PascalCase.cmake` | `LadybyteModule.cmake` |
| Namespace | `snake_case` | `ladybyte::core::memory` |
| Class / struct / enum / concept | `PascalCase` | `PixelBuffer` |
| Type alias / template type parameter | `PascalCase` | `WindowId`, `ValueType` |
| Function / method | `camelCase` | `requestRedraw()` |
| Variable / parameter | `camelCase` | `pixelCount` |
| Non-public data member | `camelCase_` | `pixelCount_` |
| Public aggregate member | `camelCase` | `width` |
| Constant / enum value | `PascalCase` | `DefaultAlignment`, `EventType::Closed` |
| Preprocessor macro | `UPPER_SNAKE_CASE` with `LADYBYTE_` prefix | `LADYBYTE_HAS_TEXT` |
| Header / source file | `snake_case` | `font_manager.h`, `font_manager.cpp` |
| Example directory | `kebab-case` | `hello-window` |
| Markdown architecture document | `UPPER_SNAKE_CASE.md` at root | `ARCHITECTURE.md` |
| Documentation page | `kebab-case.md` | `native-windowing.md` |

### 7.1 Namespaces and headers

All public symbols belong to `ladybyte` or a module-owned nested namespace. Use lower-case namespace names and the canonical brand spelling **Ladybyte** in prose. Avoid unnecessary abbreviations and inconsistent casing (`LadyByte`, `LadybyteUI`, `LBUI`) in newly introduced names.

```cpp
#include <ladybyte/core/memory/allocator.h>
#include <ladybyte/ui/widgets/button.h>

namespace ladybyte::ui {

class Button;

} // namespace ladybyte::ui
```

Use `.h` for headers, `.cpp` for C++ implementation files, and `.mm` for Objective-C++ implementation files. C and Objective-C sources may use their conventional extensions when required by a backend. Preserve the repository's existing include-guard policy until a consistent policy is adopted.

Each public header must compile independently and include what it uses. Public headers must not rely on implicit inclusion order, private headers, or a global `using namespace` declaration. Source files should include their corresponding public header first, followed by Ladybyte, dependency, and standard library headers in consistent groups.

Use `detail` for implementation-only namespaces. A symbol in a public `detail` namespace is not a supported API; use it only when implementation must be visible to consumers (for example, templates). Prefer source-private implementation otherwise.

### 7.2 Functions and types

Use meaningful nouns for types and verbs for operations. Prefer descriptive boolean names such as `isVisible()`, `hasFocus()`, and `canPresent()`. Avoid abbreviations unless established in the domain (`GPU`, `CPU`, `UI`, `ID`); in camelCase identifiers prefer readable forms such as `gpuDevice` and `windowId`.

```cpp
namespace ladybyte::graphics {

enum class Origin : std::uint8_t { TopLeft = 0, BottomLeft };

using PixelBuffer = BasicPixelBuffer<const std::byte>;
using MutablePixelBuffer = BasicPixelBuffer<std::byte>;

} // namespace ladybyte::graphics
```

Names must reflect semantics: `create` constructs a resource, `find` searches without implying creation, and `get` retrieves an existing value. Document ownership and failure behavior rather than relying on naming alone. Do not rename external API symbols, externally defined identifiers, or platform entry points merely to match Ladybyte conventions.

## 8. Public API and resource management

- Prefer RAII for owned resources and deterministic cleanup. Express ownership using values, appropriate smart pointers, or documented owning handles; raw pointers and references should normally be non-owning.
- Avoid leaking third-party types through public signatures, base classes, templates, or public headers. Use private adapters, opaque implementation objects, or framework-owned data contracts where appropriate.
- Do not use global mutable state as a substitute for application or subsystem ownership. Where process-wide state is necessary, document initialization, teardown, and synchronization.
- Document thread safety, thread affinity, callback reentrancy, lifetime requirements, and error behavior for public interfaces where relevant.
- Use the established Core error and diagnostic conventions. Until a unified error model is approved, do not introduce a competing framework-wide result or exception policy as part of file restructuring.
- Preserve existing allocator and memory tracking semantics. Ensure resources are released by the appropriate owner and allocation domain.
- Public API compatibility should be preserved where practical. Intentional breaking changes require migration notes and coordinated consumer updates; no stable binary ABI is assumed by this document.

## 9. CMake and dependency management

```text
cmake/
├── LadybyteModule.cmake
├── LadybyteOptions.cmake
├── LadybyteVersion.cmake
├── LadybyteDependencies.cmake
├── dependencies/
│   ├── Spdlog.cmake
│   ├── Cairo.cmake
│   ├── Pango.cmake
│   └── HarfBuzz.cmake
├── tooling/
│   ├── Warnings.cmake
│   ├── Sanitizers.cmake
│   ├── StaticAnalysis.cmake
│   ├── Coverage.cmake
│   └── Fuzzing.cmake
├── packaging/
│   └── LadybyteConfig.cmake.in
└── toolchains/
```

The root `CMakeLists.txt` configures the project, feature selection, shared tooling, dependency resolution, module inclusion, and packaging. Module-local CMake files declare source files, include directories, compile requirements, link dependencies, and module-specific settings. Reuse the existing module helper rather than creating duplicate build abstractions.

Prefer target-based CMake. Use explicit sources and target-local properties; avoid global include directories, global compile definitions, and implicit source discovery. List public and private usage requirements accurately. Static libraries are the default for compiled modules; header-only modules may be interface libraries.

Illustrative target definition (the existing helper should implement the equivalent where possible):

```cmake
add_library(ladybyte-text STATIC
    src/font_manager.cpp
    src/text_layout.cpp
)
add_library(ladybyte::text ALIAS ladybyte-text)

set_target_properties(ladybyte-text PROPERTIES EXPORT_NAME text)

target_include_directories(ladybyte-text PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

target_link_libraries(ladybyte-text
    PUBLIC ladybyte::graphics
    PRIVATE ladybyte::core
)
```

The example assumes the public text headers expose graphics types but not Core types. In actual targets, classify each dependency according to the real interface. A static library's private link dependencies may still be needed by its final consumer; installed package configuration must resolve those dependencies without unnecessarily exposing their headers or compile flags.

### 9.1 Module selection and packaging

Feature options should use `LADYBYTE_BUILD_<MODULE>`. Retain and migrate existing options deliberately; do not silently change their meanings. Dependency resolution must either enable required modules according to a documented policy or fail at configuration time with a clear explanation. Unrelated features must not be enabled as side effects.

Consumers should link the modules they use:

```cmake
find_package(Ladybyte CONFIG REQUIRED)
target_link_libraries(my_application PRIVATE ladybyte::app ladybyte::ui)
```

A convenience `ladybyte::ladybyte` target may aggregate the enabled modules. It must not be required by individual module tests or libraries. The installed package must provide consistent exported target names and relocatable include paths. The above consumer interface is the desired contract, subject to packaging implementation.

Representative build profiles are Core-only, headless Text, standalone CPU Canvas, desktop UI, and future 2D/3D game profiles. These are validation goals, not claims about existing presets.

### 9.2 External dependencies

Each external library must have a single dependency-resolution owner. Use installed or toolchain-provided packages where appropriate, with reproducible pinned acquisition as a fallback when supported. Do not manually vendor third-party source into the repository. Network-dependent acquisition must have a documented offline/pre-provisioned alternative.

- spdlog belongs to the Core logging implementation.
- GLM 1.0.3 belongs to the Math implementation. Its license notice is installed with Math.
- Pango and HarfBuzz belong to Text implementation.
- Cairo may be shared by Canvas, Image, and Text adapters, but its dependency resolution must not belong exclusively to any one of those modules.

Record versions, license obligations, build requirements, and supported target platforms. Cross-compilation must use target-compatible dependencies, not accidentally resolve host libraries. Do not assume every upstream dependency can be fetched and built with CMake alone.

## 10. Tests, examples and benchmarks

```text
tests/
├── CMakeLists.txt
├── unit/
│   ├── core/
│   ├── platform/
│   ├── app/
│   ├── text/
│   ├── image/
│   ├── canvas/
│   └── ui/
├── integration/
├── consumer/
├── regression/
├── fuzz/
└── fixtures/
    ├── fonts/
    └── images/
```

Unit test directories mirror module ownership. Prefer module-specific test executables linking the target under test rather than the umbrella library. Integration tests exercise cross-module behavior. Consumer tests build against the installed package and check public headers and exported dependencies. Regression tests document reproducible defects; fuzz tests cover appropriate parsers and boundary-sensitive code.

Test files should use `test_<subject>.cpp`; test targets should use `ladybyte-<module>-tests` or a descriptive equivalent. Benchmarks belong under `benchmarks/<module>/` and examples under `examples/<module>/<example-name>/`. Test fixtures must be deterministic and redistributable.

CI should validate supported combinations of compilers, platforms and module selections, including a Core-only build and a headless build. Sanitizers, static analysis, coverage and fuzzing should be enabled through dedicated build options or presets where supported. Native backend tests that cannot run headlessly must be identified separately.

## 11. Documentation and architectural decisions

Ladybook, under `docs/`, is the developer-facing documentation. It should include getting-started guides, module references, platform capability information, build instructions, architecture explanations, and migration notes. Keep this root document as the canonical high-level architecture and naming policy; link to it from Ladybook rather than duplicating the rules.

Significant architectural decisions should be recorded in `docs/architecture/decisions/` using names such as `0001-module-boundaries.md`. Each decision should include its status, context, decision, alternatives, consequences, and any migration requirements. Record exceptions to this document when they affect public API, module ownership, dependency direction, platform behavior, or build contracts.

## 12. Incremental restructuring plan

The refactor should preserve functionality rather than combine structural migration with unrelated new features.

1. Establish naming and dependency rules and capture a baseline build/test result.
2. Standardize CMake module helpers, dependency resolution, tooling, and packaging.
3. Reorganize Core into cohesive subsystems without changing behavior.
4. Extract shared graphics types from existing Text, App, and UI code.
5. Separate native Platform implementation from App orchestration.
6. Reorganize Text and isolate typography dependencies.
7. Extract Image and Canvas responsibilities from UI.
8. Split UI public headers and widget/layout implementations.
9. Reorganize module tests, consumer tests, examples, and benchmarks.
10. Update Ladybook, CI, package exports, and compatibility/migration documentation.

Prefer focused, reviewable commits and use file moves that preserve history where practical. Keep supported build configurations passing after each migration step, or explicitly document temporary blockers. Compatibility forwarding headers or aliases may be used during migration when practical; remove them only under an agreed compatibility policy.

## 13. Contribution review checklist

Before merging a new module or structural change, verify:

- [ ] The affected module has a documented responsibility and no forbidden dependency.
- [ ] Public and private code are separated, and public headers compile independently.
- [ ] New identifiers, paths, namespaces and targets follow the naming conventions.
- [ ] Resource ownership, lifetime, thread affinity and error behavior are documented where applicable.
- [ ] Platform-specific and third-party details remain behind intentional interfaces.
- [ ] CMake usage requirements and installed package dependencies are correct.
- [ ] Unrelated modules can remain disabled; the dependency graph contains no cycles.
- [ ] Existing behavior is preserved or intentional API changes are documented.
- [ ] Relevant tests and supported build profiles pass, or limitations are recorded explicitly.
- [ ] Architecture documentation and Ladybook are updated when contracts change.

## 14. Decisions still open

This document intentionally does not choose the C++ standard, GPU APIs, physics library, scripting language, ECS design, ABI policy, universal error model, or exact dependency versions. Existing project requirements remain in effect until changed explicitly. Platform capability parity, cross-compilation feasibility and precise backend interfaces must be validated as implementation progresses.

The target module boundaries, naming details not already established in the repository, and directory conventions in this document are proposals to be approved during restructuring.
