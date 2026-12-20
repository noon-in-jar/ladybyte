# Package and load application assets

This example embeds a theme, stores licensed fonts and PNGs in an
external package, and streams a level soundtrack. See the
[resource manual](../manual/resources/Resources.md) for all settings.
A small self-contained fixture lives in `modules/resources/tests/project`.

## Prepare the project

Place Ladybyte in `external/ladybyte`. Provide your own
`data/fonts/Inter.ttf` and its required license under `data/fonts/`,
`data/images/logo.png`, `data/audio/music.ogg`, and `data/native/table.bin`.
The native file is ordinary data for a path-based API. Add
`data/config.txt` containing a display name. Save the following as
`resources.toml`.

```toml
[resources]
root = "data"

[defaults]
compression = "zstd"
cache_policy = "weak"

[[package]]
name = "theme"
mount = "builtin://"
strip_prefix = "theme/"
include = ["theme/**"]
embed = true
mount_policy = "startup"

[[package]]
name = "content"
include = ["images/**", "fonts/**", "styles/**", "native/**", "config.txt"]
cache_policy = "lru"
cache_budget = "64 MiB"

[[package]]
name = "audio"
include = ["audio/**"]
compression = "none"
load_policy = "stream"
mount_policy = "manual"
dependencies = ["content"]

[[rule]]
pattern = "**/*.png"
compression = "none"

[[rule]]
pattern = "fonts/**/*.ttf"
unpack_policy = "extract_on_demand"
cache_policy = "persistent"

[[rule]]
pattern = "native/**"
unpack_policy = "extract_on_demand"
extract_to = "cache://native/"

[[group]]
name = "level_01"
packages = ["audio", "content"]
preload = ["app://config.txt"]
```

Save `label { color: #334455; }` in `data/theme/base.css`. Create
`data/styles/main.css` with these rules.

```css
@import "builtin://base.css";
@font-face {
  font-family: "Game";
  src: url("../fonts/Inter.ttf");
}
label { font-family: "Game"; }
.logo { background-image: url("../images/logo.png"); }
```

The adapter accepts simple imports, one source per family and PNG
backgrounds. Imported URLs resolve from their own file. Native registration
uses [Pango's font map](https://docs.gtk.org/Pango/method.FontMap.add_font_file.html)
on Pango 1.56 or newer. The memory-backed font loader works independently.
Pango resolves missing glyphs through its normal fallback mechanism.

## Build and run

Use this `CMakeLists.txt`. For cross builds, pass `HOST_TOOL` with the
absolute path to a native lbpack executable. Install places external
archives and the catalog in `bin/resources`. Add `NO_INSTALL` to skip this.

```cmake
cmake_minimum_required(VERSION 4.0)
project(ResourceDemo LANGUAGES C CXX)
add_subdirectory(external/ladybyte)
add_executable(demo main.cc)
target_link_libraries(demo PRIVATE ladybyte::assets)
ladybyte_add_resources(TARGET demo CONFIG resources.toml
    OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/resources")
install(TARGETS demo RUNTIME DESTINATION bin)
```

Save the following as `main.cc`. Pass absolute resource and private cache
directories so launching from a different working directory has no effect.
Pass a third directory to enable development overrides.

```cpp
#include <ladybyte/assets.h>
#include <ladybyte/graphics/image.h>
#include <ladybyte/ui/context.h>
#include <array>
#include <fstream>
#include <iostream>

using namespace ladybyte;
using namespace ladybyte::resources;
struct DisplayName { std::string text; };

int main(int argc, char** argv) try {
  if (argc < 3) return 2;
  ResourceManager resources(3);
  resources.extractionRoot("cache://", argv[2]);
  assets::registerLoaders(resources);
  resources.registerLoader<DisplayName>([](const ResourceLoadContext& ctx) {
    auto data = ctx.load<Bytes>(ctx.uri);
    return std::make_shared<DisplayName>(std::string(
      reinterpret_cast<const char*>(data->data()), data->size()));
  }, [](const DisplayName& name) { return name.text.size(); });
  if (argc > 3) {
    resources.vfs.mount("app://", std::make_shared<DirectoryMount>(argv[3]), 100);
  }
  resources.initialize(embeddedResources(), argv[1]);
  resources.preloadGroup("level_01", [](size_t done, size_t total) {
    std::cout << done << "/" << total << '\n';
  });
  ui::Context context;
  assets::applyStyleSheet(context, resources, "app://styles/main.css");
  auto font = resources.load<assets::Font>("app://fonts/Inter.ttf");
  std::cout << font->family << " " << font->weight << '\n';
  auto picture = resources.loadAsync<graphics::ImageData>("app://images/logo.png");
  auto name = resources.load<DisplayName>("app://config.txt");
  std::cout << name->text << '\n';
  auto audio = resources.openStream("app://audio/music.ogg");
  std::array<std::byte, 4096> block;
  uint64_t offset = 0;
  while (auto n = audio->readAt(offset, block)) {
    // Deliver the first n bytes to the application's audio decoder.
    offset += n;
  }
  auto lease = resources.materialize("app://native/table.bin");
  std::ifstream native(*lease, std::ios::binary);
  if (!native) return 3;
  resources.unmountGroup("level_01");
  auto image = picture.get();
  std::cout << image->size().width << " pixels, " << offset << " audio bytes\n";
} catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 1;
}
```

```sh
cmake -S . -B build -DBUILD_TESTING=OFF
cmake --build build --target demo
build/demo "$PWD/build/resources" "$PWD/build/cache"
build/demo "$PWD/build/resources" "$PWD/build/cache" "$PWD/data"
```

Both runs should report the same dimensions and byte counts. In a long-running
development loop, call `resources.pollChanges()` before refreshing the
stylesheet or requesting new handles. Old handles retain their content.

## Use images in LBX

Pass the resource manager into the component's ordinary C++ scope.
The existing source property accepts a decoded image handle.

```cpp
auto Logo(ladybyte::resources::ResourceManager& resources) {
  using namespace ladybyte::ui::declarative;
  return <Image source={resources.load<ladybyte::graphics::ImageData>(
    "app://images/logo.png")} />;
}
```

Compile-time includes remain ordinary LBX dependencies. To verify the
package pipeline without adding personal assets, build
`ladybyte-resource-tests` and run `ctest --test-dir build -R resources`
in a Ladybyte build with testing enabled.
