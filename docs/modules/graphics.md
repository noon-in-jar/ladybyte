# Graphics

Graphics defines shared data types for Image, Platform, Text and UI. Include
`<ladybyte/graphics.h>` and link `ladybyte::graphics`. The library uses the
C++ standard library. The umbrella `<ladybyte.h>` includes Graphics when
the linked targets provide `LADYBYTE_HAS_GRAPHICS=1`.

```cmake
find_package(ladybyte CONFIG REQUIRED COMPONENTS graphics)
target_link_libraries(my_target PRIVATE ladybyte::graphics)
```

| Public header | Contents |
| --- | --- |
| `<ladybyte/graphics/color.h>` | Straight RGBA color with components in the range [0, 1] |
| `<ladybyte/graphics/geometry.h>` | Points, sizes, top-left rectangles and affine transforms |
| `<ladybyte/graphics/pixel_format.h>` | Component order, storage widths, color space and alpha mode |
| `<ladybyte/graphics/pixel_buffer.h>` | Pixel layout, origin, and read-only and writable borrowed buffers |
| `<ladybyte/graphics/math.h>` | Optional conversions to Math vectors and matrices |

For Math conversions, include the last header separately and link
`ladybyte::math`. Installed consumers can request both components with
`find_package(ladybyte CONFIG REQUIRED COMPONENTS graphics math)`.

## Pixel buffers

The two stored rows below have an eight-byte stride. The 12-byte allocation includes padding after the first row and ends after the final active pixel.

```cpp
#include <array>
#include <cstddef>
#include <ladybyte/graphics.h>

int main() {
    using namespace ladybyte::graphics;
    std::array<std::byte, 12> storage{};
    const MutablePixelBuffer view{
        {1, 2, 8, PixelFormat::RGBA8, ColorSpace::SRGB,
         AlphaMode::Straight, Origin::TopLeft},
        storage,
    };
    if (view.validate() != PixelBufferError::Valid)
        return 1;
    auto first = view.row(0);
    first[0] = std::byte{255};
    first[3] = std::byte{255};
}
```

A buffer borrows storage from the caller or another module. Keep that
storage alive and at the same address for as long as any view is in use.
The layout records dimensions, a positive byte stride and component
alignment. The data address and stride must align to the component byte
width. `row(y)` returns active bytes in storage order and omits padding.
Graphics accepts a final row without trailing padding.

X increases to the right. Stored row zero is the top row for `TopLeft`
and the bottom row for `BottomLeft`. The format describes where and how a
component is stored. Color space and alpha mode describe how values are
interpreted. Premultiplied samples store color channels already scaled by
alpha. Image owns image allocations and adds channel interpretation and
codec metadata. Read-only and mutable image views can expose their storage
through `pixel_buffer()`.

## Window frames

`app::PixelBuffer::pixel_buffer()` exposes a valid frame as a read-only
Graphics view without copying. It preserves dimensions, stride and the
original byte span, including final-row padding. The view uses a top-left
origin and leaves color space unspecified. The window API requires all
padded rows to fit in the frame and applies its own size limits.

| Window encoding | Graphics format | Alpha mode |
| --- | --- | --- |
| `rgba8` | `RGBA8` | Straight |
| `argb32Premultiplied`, little-endian host | `BGRA8` | Premultiplied |
| `argb32Premultiplied`, big-endian host | `ARGB8` | Premultiplied |

The packed window encoding stores native-endian `0xAARRGGBB` words.
The Graphics format names in the table give the actual byte order in
memory. A view borrowed from a window framebuffer follows the lifetime
of that framebuffer's storage.
