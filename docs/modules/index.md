# Modules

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

`semanticVersion()` returns the comparable major, minor and patch components.
`buildInfo()` describes the linked Core binary and compiler. Its string
views have static lifetime. `isDebugBuild()` and `isReleaseBuild()` report
whether Core was compiled without or with `NDEBUG`, respectively.

```cpp
#include <ladybyte/core/version.h>

auto version = ladybyte::core::semanticVersion();
auto build = ladybyte::core::buildInfo();
```

### System information

```cpp
#include <ladybyte/core.h>

auto cpu = ladybyte::core::system::cpuInfo();
auto ram = ladybyte::core::system::memoryInfo();
auto disk = ladybyte::core::io::filesystem::storageInfo("."); // defaults to the current directory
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

```{literalinclude} ../../examples/platform/hello-window.cpp
:language: cpp
```

:::::{container} module-cards
::::{container} module-card
```{module-badge} platform
```

[Platform](platform/index.md)

Native windows, native event collection and software presentation.

[App](app/index.md) adds lifecycle, execution and input state.

```{container} dependency-indicator
Core and Graphics
```
::::
:::::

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

## Canvas

```{literalinclude} ../../examples/canvas/offscreen/main.cpp
:language: cpp
```

Configure with `-DLADYBYTE_CANVAS=ON`, link `ladybyte::canvas`, and include
`<ladybyte/canvas.h>`. Canvas enables Image and Text and works in processes
without a window or application loop. Use `-DLADYBYTE_WINDOWING=OFF` for builds
without native window backends.

`canvas::Painter` targets a `canvas::Surface`. Surface copies share pixel storage,
and a painter keeps its target alive. Serialize access to shared surfaces.
`Surface::pixels()` borrows a top-left, native-endian, premultiplied sRGB
`graphics::PixelBuffer`. Call `imageView()` to borrow it as an Image view, or
`Surface::fromImage()` to copy a source view into an independent surface. Keep
an owner alive while using either borrowed view. `Painter::text()` accepts a
`text::TextLayout`.

Enable `-DLADYBYTE_CANVAS_EXAMPLE=ON` alongside Canvas, build the
`canvas-offscreen` target, and run it with an optional PNG output path.
The source in `examples/canvas/offscreen/main.cpp` fills and strokes paths
and saves the result through the Image module. See the
{ref}`Canvas API reference <canvas-api>` for the drawing interface.

## Application UI

```{literalinclude} ../../examples/hello-ui/main.cpp
:language: cpp
```

Configure with `-DLADYBYTE_UI=ON`, link `ladybyte::ui` and include
`<ladybyte/ui.h>`. UI enables Canvas, Text and Image automatically and links
App. Existing UI drawing names resolve to Canvas types. `ui::Image` adapts Canvas pixels for
window presentation.
Pass a `text::TextLayout` to `ui::Painter::text` to draw it. The UI header
also re-exports the typography types for existing callers. Core and Platform
builds can leave both options off.

Create widgets with `std::make_shared`. A parent keeps its children alive.
Keep the connection returned by `ui::View::attach` alive while the window
needs input and painting. Use `invalidate()` for appearance changes and
`invalidate(true)` when the content needs measuring again.

Use `ui::ImageLoader::loadImage` or `decodeImage` to detect supported formats,
including PNG and JPEG, and receive Image module errors. The existing
`ImageLoader::file` and `ImageCache::load` return an empty surface on failure.
Assign a custom `ImageLoader::Decoder` to handle encoded bytes in `file`.

Pass an `image::ImageView` to `ui::Image::fromImage` or
`ui::ImageView::setImage` to copy its pixels into a top-left, native
premultiplied surface. Source rows can be padded or bottom-up. Untagged pixels
are treated as sRGB. `ui::Image::imageView` borrows the surface storage, so keep
a surface owner alive while using it. Use `ui::Image::save` with Image encode
options to write a supported format or `savePng` for PNG.

See the {ref}`UI reference <ui-api>` for drawing,
layout and widget callbacks.

## Image

Link `ladybyte::image` and include `<ladybyte/image.h>` to decode images and
write encoded files. The decoded Image owns the pixels used by the encoder.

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

## Module guides

```{toctree}
platform/index
app/index
memory
logging
events
math
graphics
```


## Core migration

| Existing entry point | Canonical entry point |
| --- | --- |
| `<ladybyte/core/logging.h>`, logging names in `ladybyte::core` | `<ladybyte/core/io/logging.h>`, `ladybyte::core::io::logging` |
| `<ladybyte/core/system.h>`, host and build queries in `ladybyte::core` | `<ladybyte/core/system/info.h>`, `ladybyte::core::system` |
| `ladybyte::core::storageInfo` | `<ladybyte/core/io/filesystem.h>`, `ladybyte::core::io::filesystem::storageInfo` |
| Native event payloads, stages and filters formerly in Core | `<ladybyte/platform/events.h>` and `<ladybyte/app/dispatcher.h>` |

Existing public includes and root namespace aliases are transitional. The
old lowercase enum spellings remain aliases of the PascalCase entries.
Recompile clients against the new archive because namespace moves change
compiled symbols. Callers of the former private logging helper can include
`<ladybyte/core/io/logging/log_id.h>` and use `io::logging::logId`.

Configure with `-DLADYBYTE_CORE_ONLY=ON` for a Core-only build. The installed
package continues to export `ladybyte::core` and resolves spdlog for the final
static link.
