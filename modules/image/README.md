# Image

Link `ladybyte::image` and include `<ladybyte/image.h>`. Enable the module with
`LADYBYTE_IMAGE`. It builds by default unless `LADYBYTE_CORE_ONLY` is enabled.

`Image` owns its storage. Use `clone()` or `copy_from()` for an independent copy.
A view borrows the pixel memory. Keep the allocation alive and retain compatible
metadata while using a view. Coordinates index stored rows from the declared
origin. `row()` and `pixel()` return empty spans for out-of-range coordinates.
A view spans through its final active row and preserves the parent stride in
subviews. Region copy rejects overlapping ranges, except for an exact self-copy.

The decoder recognizes PNG, JPEG, BMP, TGA, GIF, PSD, Radiance HDR and binary PNM.
GIF yields the first frame and PSD yields the composited image. Softimage PIC is
recognized by signature and is unsupported by the pinned stb revision. PNG,
JPEG, BMP, TGA and Radiance HDR are available for encoding. The ordinary encoders
take 8-bit components and the HDR encoder takes floating-point components.

Stream decoding reads from the current stream position to EOF within the input
limit. File decoding identifies the format from bytes, regardless of extension.
A supplied format hint must agree with the detected format. The decoded byte
limit applies to the final pixel representation. The codec can use additional
temporary storage. Independent calls can run concurrently.

Decoded color space defaults to unknown. Supply an assumed color space to label
the source, or call `convert_color_space()` to transform known sRGB and linear
sRGB samples. Use `convert_origin()` to reverse stored rows and keep image
appearance when changing the origin. Encoder output origin chooses which
source row is written first.

See the [vendored revision](stb/vendor/REVISION.md) for codec provenance.

## Decode and save a PNG

Run this program with an `input.png` in the working directory. Keep the decoded image alive until the encoder finishes using its view.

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
