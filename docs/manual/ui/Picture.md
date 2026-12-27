# Picture and Source

Picture extends the existing Image widget with ordered responsive bundle
resources. It has one native image view, not a row of images. Source is a
nonvisual value, like Option, and has no independent layout or input state.
The Web renderer uses a real `picture` / `source` / `img` structure; SDL,
UIKit and AppKit reuse their Image projection.

## Shared LBX

```cpp
using namespace ladybyte::ui::declarative;
return <Picture src="app://images/cover.png" alt="Cover illustration"
                fit={ImageFit::Contain} css="width:240px;height:120px">
  <Source media="(min-width: 700px)" srcset="app://images/wide.png 1x, app://images/wide-2x.png 2x"/>
  <Source media="(orientation: portrait)" srcset="app://images/portrait.png"/>
</Picture>;
```

The `src` (or `source`) attribute supplies the fallback Image URI, `alt`
and `fit` belong to the same widget. Unlike literal HTML, LBX does not
require a separately mounted Image child: Picture itself owns the fallback
image view. Source children are ordered metadata. The Picture widget keeps
its identity and layout styling when the viewport changes.

## Imperative C++

```cpp
#include <ladybyte/ui/picture.h>

auto& picture = panel.createElement<ui::Picture>();
picture.setSources({
  ui::Source("app://images/wide.png 1x, app://images/wide-2x.png 2x")
    .media("(min-width: 700px)"),
  ui::Source("app://images/portrait.png").media("(orientation: portrait)")
});
picture.setSource("app://images/cover.png");
picture.setAlt("Cover illustration");
picture.setFit(ui::ImageFit::Contain);
picture.setCss("width:240px;height:120px");
```

`Picture(Source().srcset(...).media(...)).src(...).alt(...)` is the
equivalent declarative C++ builder. `setSources` can replace the list
after mounting. The original `sourceUri()` is the fallback URI, not an
inspection of browser `currentSrc`.

## Selection contract

- Only canonical `app://` and `builtin://` public resource URIs are accepted.
  No external URLs, filesystem paths, remote image downloads or data URLs
  are introduced.
- Source order is significant. Among matching sources, choose the smallest
  descriptor that meets the desired display density/width, otherwise the
  largest. If decoding or lookup fails, try the remaining candidates, later
  matching sources, and finally the Picture fallback. If all fail, the
  raster is empty (Web/Apple retain the alternative text).
- `srcset` accepts a single URI, comma-separated positive density
  descriptors (`1x`, `2x`), or integral width descriptors (`320w`, `640w`).
  Do not mix width and density descriptors or repeat the same descriptor.
  Width selection uses `sizes="100vw"` (default) or a fixed logical pixel
  slot such as `sizes="240px"`. It is not a full CSS sizes expression parser.
- `media` supports parenthesized `min-width`, `max-width`, `min-height`,
  `max-height` in px, and `orientation: portrait/landscape`, joined by
  `and`. Conditions use the full logical host viewport, not a widget's box.
- The host publishes `ViewportMetrics::pixelRatio` (display pixels per
  logical UI unit) alongside viewport dimensions; selection changes on
  resize, rotation or display-density changes. Unchanged candidate order is
  not reloaded.
- `type` accepts an image MIME label and skips mismatched file extensions, but the existing resource loader
  determines actual decode support. Use PNG for the common portable target;
  no additional native codecs are installed.
- Descriptor density selects a resource; the existing Image intrinsic sizing
  rules still apply. Use explicit CSS dimensions for consistent logical boxes
  when alternate resources have different raster sizes.

Full browser media-query syntax, arbitrary CSS sizes, browser-equivalent
format negotiation and automatic density-corrected intrinsic dimensions
are not implemented. Apple source adapters require an actual SDK/device
runtime test. This feature does not introduce Audio, Video or scripting.
