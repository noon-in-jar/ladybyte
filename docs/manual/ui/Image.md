# Image

[Image](api:ui::Image) displays a shared raster without receiving pointer
input. Decode once before constructing the view. Link the graphics module
for PNG decoding. Other codecs are outside the current loader.

```cpp
auto decoded = graphics::loadPng("icon@2x.png", 2);
if (!decoded) throw std::runtime_error(decoded.error());
auto& icon = panel.createElement<ui::Image>();
icon.setSource(*decoded);
icon.setFit(ui::ImageFit::Contain);
icon.setAlignment({0, 0.5f});
```

Use `graphics::decodePng(bytes, density)` with a span of bytes in memory.
Both loaders return an owned error on failure. For generated pixels,
construct a shared immutable [ImageData](api:graphics::ImageData) from
dimensions, tightly packed premultiplied ARGB words and positive density.
A recorded frame holds its own reference until its commands are released.

```cpp
Image().source(image).fit(ImageFit::Cover).opacity(0.8f)
```

```cpp
<Image source={image} fit={ImageFit::Contain}
  filter={ladybyte::graphics::Filter::Nearest} css="width:64px;height:64px" />
```

On Web, `Image` is currently declarative-only and accepts an exported
resource URI rather than decoded pixels. For example, in a Web LBX
component:

```cpp
inline auto WebArtwork() {
  return <Image source="app://images/cover.png" alt="Album cover"
    css="width:64px;height:64px" />;
}
```

Use an existing exported resource URI; see [browser applications](../application/Web.md).
The native source and image-fit setters above are not yet a shared API.

The default Contain preserves proportions, Cover crops excess, Stretch
fills both axes independently and Natural keeps the intrinsic size.
The source rectangle uses integer pixels. Its size divided by density
gives the intrinsic logical size. Null sources and invalid crops leave
the styled frame empty. Content is clipped to the padded area. Alignment
uses fractions of remaining space, centered by default. Filtering defaults
to bilinear. Opacity affects the raster only.
