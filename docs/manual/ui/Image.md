# Image

[Image](api:ui::Image) displays a raster without receiving pointer input.
SDL native, Web and the initial UIKit backend support the same resource URI, alternative text and fit API in imperative C++ and LBX.

## Imperative C++

Use a canonical exported `app://` or `builtin://` resource URI. For portable
projects use PNG files, supported by all three backends.

```cpp
#include <ladybyte/ui/image.h>

// panel belongs to an initialized application context.
auto& cover = panel.createElement<ui::Image>();
cover.setSource("app://images/cover.png");
cover.setAlt("Album cover");
cover.setFit(ui::ImageFit::Contain);
cover.setCss("width:300px;height:300px");
```

The native project initialization already calls
`assets::bindStyles(context, manager)` after `assets::registerLoaders(manager)`.
That function binds the image resource lookup as well as styles. The
manager must outlive the context. A custom native host may supply
`context.setImageLoader(loader)`, returning a decoded
`graphics::ImageResource` for the supplied URI.

Web uses the exported resource manifest; UIKit resolves the same URI through the app bundle manifest and renders it using UIImageView. The portable URI API does not accept external URLs, path traversal or a CSS `url(...)` expression.

## Declarative C++ and LBX

With `ladybyte::ui::declarative` in scope, use
`Image().source(uri).alt("Album cover").fit(ImageFit::Cover)`.
No platform conditional is required for the resource source.

```cpp
inline auto Artwork(std::string uri) {
  using namespace ladybyte::ui::declarative;
  return <Image source={uri} alt="Album cover" fit={ImageFit::Cover}
    css="width:300px;height:300px" />;
}
```

An empty URI clears the image. A changed URI on an attached image is
resolved before replacing its previous source; missing resources throw.
A URI assigned to a detached native image is resolved on its first
intrinsic-size query or layout after attachment; a detached Web or UIKit image resolves during mounting. A native image moved between contexts
resolves against the new context's loader. Assign the URI again to
refresh a native resource explicitly; a matching unchanged declarative
property does not reload it.

The default Contain preserves proportions, Cover crops excess, Stretch
fills both axes independently, and Natural keeps intrinsic size
(clipped if necessary). Web uses CSS object-fit semantics; explicit CSS
may override it. Alternative text is metadata on native and becomes the
HTML alt attribute on Web and the native accessibility label on UIKit. Supply meaningful alt text or an empty string for decoration. UIKit supports basic surface CSS, but CSS background images remain unsupported. SDL-native accessibility announcement is not implemented.

For responsive alternatives and fallback selection, see [Picture and Source](Picture.md).

## Native decoded images

Existing native decoded-resource callers continue to work. Link the
graphics module for PNG decoding. Other codecs are outside the current
native loader.

```cpp
auto decoded = graphics::loadPng("icon@2x.png", 2);
if (!decoded) throw std::runtime_error(decoded.error());
auto& icon = panel.createElement<ui::Image>();
icon.setSource(*decoded);
icon.setFit(ui::ImageFit::Contain);
icon.setAlignment({0, 0.5f});
```

Use `graphics::decodePng(bytes, density)` with a span of bytes in memory.
For generated pixels, construct a shared immutable
[ImageData](api:graphics::ImageData) from dimensions, tightly packed
premultiplied ARGB words and positive density. A recorded frame holds
its own reference until its commands are released.

```cpp
Image().source(decodedImage).fit(ImageFit::Cover).opacity(0.8f)
```

```cpp
<Image source={decodedImage} fit={ImageFit::Contain}
  filter={ladybyte::graphics::Filter::Nearest} css="width:64px;height:64px" />
```

Assigning decoded pixels replaces any URI; `setSource(nullptr)` clears
the decoded source. The native source rectangle uses integer pixels.
Its size divided by density gives the intrinsic logical size. Null
sources and invalid crops leave the styled frame empty. Content is
clipped to the padded area. Alignment uses fractions of remaining
space, centered by default. Filtering defaults to bilinear. Opacity
affects the raster only. Decoded pixels, source cropping, alignment,
filter and raster opacity setters remain native-specific; do not use
them from a portable Web component.

AppKit loads public packaged images through NSImageView; the Cover mode crops without distorting aspect ratio. Alt text projects to native accessibility. Apple runtime validation is pending.
