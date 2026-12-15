# LadyByte brand kit

![LadyByte — Tiny bug. Big worlds.](banner.svg)

Use **LadyByte** in prose and **ladybyte** in new lowercase brand identifiers.
Use `ladybyte` for the CMake target and include directory, `ladybyte` for the
C++ namespace and `LADYBYTE_` for macro names. Keep the tagline short and punctuated as **Tiny bug. Big worlds.**

## Logos

| Asset | Where to use it |
| --- | --- |
| [Banner](banner.svg) | Repository headers and documentation covers in either theme |
| [Dark lettering](logo.svg) · [Light lettering](logo-dark.svg) | Transparent wordmarks for light and dark surfaces respectively |
| [Ladybug](ladybug.svg) | Transparent mascot for illustrations and navigation |
| [Avatar](avatar.svg) | Square profile images and app tiles |

Keep the wordmark proportions and leave at least one antenna height of space
around it. Use [Chewy Regular](font/Chewy-Regular.ttf) for the wordmark, tagline
and badge labels. The SVGs use outlined lettering and need no installed font.
Chewy © 2010 Font Diner, Inc DBA Sideshow is distributed under the
[Apache License 2.0](font/LICENSE.txt). Use a readable sans serif
for body copy and a monospace font for code.

## Documentation mascots

![Core, Platform, UI, 2D, 3D, Audio and Script](modules.svg)

![Linux, Windows, macOS, Web, Android and iOS](platforms.svg)

Find icons for the current libraries in the [module icon directory](modules/).
[Math](modules/math.svg), [Graphics](modules/graphics.svg),
[Image](modules/image.svg), [Text](modules/text.svg) and [Canvas](modules/canvas.svg)
use the same mascot base as Core, Platform and UI.

Browse [platform icons](platforms/) and
[labeled badges](badges/). The [Net badge](badges/net.svg) is a concept
from the brand artwork. See the [roadmap](../../README.md#development-roadmap)
and [platform table](../../README.md#platform-support) for engineering status.

From the repository root, use a small icon beside a heading or a larger badge
on its own. Leave the alt text empty when adjacent text already names the icon.

```html
<img src="branding/modules/audio.svg" width="48" alt=""> Audio
<img src="branding/badges/linux.svg" width="100" alt="Linux">
```

## Palette

| Color | Hex | Use |
| --- | --- | --- |
| Midnight | `#0B0816` | Backgrounds, outlines and badge text |
| Hot pink | `#FF4D87` | Ladybug shell, Byte lettering and sunset |
| Violet | `#9B7CFF` | Hardware and panel borders |
| Mint | `#5FFFD1` | Screen graphics and pixel accents |
| Porcelain | `#FFF7EE` | Light lettering and mascot outlines |
