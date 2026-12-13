# Engine modules

## Core

Core reports the version embedded when the library was built. Include
`<ladybyte/core.h>` and link `ladybyte::core`, or use the umbrella
`<ladybyte.h>` and `ladybyte::ladybyte` as in the [example](../tutorials/index.md).
Core depends on the [generated version header](../architecture/index.md)
at build time. It works independently of UI and windowing.

{cpp:func}`ladybyte::core::version` needs no initialization or shutdown.
The library owns the returned string for the program's lifetime.
Do not modify or free it. The implementation reads a string literal and
the public header makes no explicit threading guarantee.

```{note}
The string describes the linked library. It does not query Git at runtime
or identify the host platform. See [platform coverage](../platforms/index.md).
```

### System information

`buildInfo()` identifies the linked Core target and CMake compiler ID and
version. Architecture and pointer width describe the binary, including
when it runs under emulation. The returned string views have static lifetime.

```cpp
#include <ladybyte/core.h>

auto build = ladybyte::core::buildInfo();
auto cpu = ladybyte::core::cpuInfo();
auto ram = ladybyte::core::memoryInfo();
auto disk = ladybyte::core::storageInfo("."); // defaults to the current directory
```

CPU name, physical core count and logical processor count are optional.
Logical processors describe hardware concurrency, not a speed measurement
or a guarantee of how many threads the scheduler will run. Linux and
Android use procfs and sysfs where accessible.

Call `memoryInfo()` again to refresh the snapshot. Total and available RAM
are optional byte counts. Windows reports available physical memory,
Linux and Android report MemAvailable, and Apple platforms estimate
available RAM from free and inactive pages. These are system figures
and may exceed application or container limits.

Pass an existing path to query its filesystem. The returned optional
contains capacity, free bytes and bytes available to the caller
(`available`). A failed query returns `std::nullopt`. Web builds report
logical concurrency when exposed by the browser and leave CPU model,
physical core count, host RAM and disk space unknown.

## Platform and windowing

Include `<ladybyte/app/window.h>` and link `ladybyte::platform`. Construct a
{cpp:class}`ladybyte::app::Window` on the main thread. Open it once,
poll it from your main loop and close it before the native host goes away.
The destructor also releases the surface. Failed opens leave a closed
instance reusable. Opening an already open window returns false.

Platform links Core and uses [native APIs](../platforms/index.md).
See [events and application loops](events.md) for state tracking and dispatch.
See the [desktop example](../tutorials/index.md) for a complete loop.

## Text

Enable `-DLADYBYTE_TEXT=ON` and link `ladybyte::text` for font discovery,
shaping and measurement without creating an application or a window.
Install Cairo, Pango 1.50 or newer with PangoCairo and PangoFT2, HarfBuzz
and Fontconfig. The backend uses Pango for layout and HarfBuzz for shaping.
The public header exposes only LadyByte and standard C++ types.

```cpp
#include <ladybyte/text.h>

ladybyte::text::TextStyle style;
style.font.family = "Lato, sans";
style.font.size = 18;
style.wrap = true;
ladybyte::text::TextLayout title("Hello, world!", style, 160);
auto size = title.metrics();
```

Use one thread for font registration and layout. Register bundled font files
with `ladybyte::text::FontManager::add` before constructing layouts,
especially on mobile and Web where the font map starts empty.
See the {ref}`typography reference <text-api>` for font and layout APIs.

## Application UI

Configure with `-DLADYBYTE_UI=ON`, link `ladybyte::ui` and include
`<ladybyte/ui.h>`. UI enables Text automatically and links Platform.
Pass a `text::TextLayout` to `ui::Painter::text` to draw it. The UI header
also re-exports the typography types for existing callers. Core and Platform
builds can leave both options off.

Create widgets with `std::make_shared`. A parent keeps its children alive.
Keep the connection returned by `ui::View::attach` alive while the window
needs input and painting. Use `invalidate()` for appearance changes and
`invalidate(true)` when the content needs measuring again.

See the {ref}`UI reference <ui-api>` for drawing,
layout and widget callbacks.

## Module guides

```{toctree}
memory
logging
events
```
