# Software presentation

Include `<ladybyte/platform/window.h>` and link Platform. A `PixelBuffer` borrows
top-down bytes until submission returns. Use native-endian premultiplied
`0xAARRGGBB` words or straight RGBA bytes. For premultiplied colors, color
components have already been scaled by alpha. `pixel_buffer()` exposes a
Graphics view with the same stride, storage, origin and alpha mode and an
unspecified color space. Call it for valid buffers only.

Dimensions must be positive and at most 32767 per axis. Each row needs
at least `4 * width` bytes. A positive stride times height must fit within
256 MiB, and the view must include padding through the final row.
Platform repacks padded rows and premultiplies straight RGBA when needed.
Repacking visits every row and straight-to-premultiplied conversion visits
every pixel. The packed path forwards a borrowed view to the backend, which
can still allocate or copy for native submission.

| Result | Application response |
| --- | --- |
| `presented` | The backend accepted submission. Keep driving the next frame as needed. |
| `unavailable` | Wait for a live visible surface, then re-query dimensions and generation. |
| `unsupported` | Identify the backend or native surface format and choose another supported path. |
| `invalid` | Correct dimensions, stride, capacity or backend size restrictions. |
| `busy` | Retry on redraw, allowing outstanding submissions to complete. |
| `failed` | Record the failure and recover or stop according to application policy. |

Application presentation requires Running and a visible dispatched surface.
On loss, release resources tied to the old generation. On recreation,
re-query geometry and rebuild. Headless keeps its own copy and returns a
borrow valid until subsequent presentation or close. See the
[CPU example](../examples/software-rendering.md) and [buffer reference](../api/presentation.md).

## Present a checkerboard

```{literalinclude} ../../../../examples/platform/software-rendering.cpp
:language: cpp
```
