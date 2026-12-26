# Ladybyte projects

## Install the SDK

Build the SDK on the machine that runs CMake, Python and the host tools.
Use CMake 4+, Ninja, a C++23 toolchain, Git and Python 3.11+ (python3 on
POSIX, python on Windows). The native SDK build fetches and installs SDL3
when it cannot find an installed SDL3 3.2+ package. Install PangoCairo 1.50+, Cairo,
GLib/GObject, HarfBuzz and pkg-config or an equivalent development SDK.
Use the matching x86 or x64 MSVC developer shell on Windows, Xcode Command Line Tools on
macOS or GCC/Clang with matching standard library headers on Linux.
Use a prefix writable by your account. The commands below start at the
Ladybyte checkout with [LBX](https://github.com/noon-in-jar/lbx) 0.1.0
(tested at `aef3184`) beside it. They include the host compiler.

If the launcher starts with Python older than 3.11 (for example, Apple's
Python 3.9 on macOS), the CLI searches PATH for `python3.11`, `python3.12`,
`python3.13` and `python3.14` in that order. It restarts with the first
interpreter that meets the minimum version.

Linux and macOS, in sh or bash:

```sh
prefix="$HOME/SDKs/Ladybyte"
cmake -S . -B build/sdk -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$prefix" -DLADYBYTE_BUILD_LBX=ON -DBUILD_TESTING=OFF
cmake --build build/sdk --config Release
cmake --install build/sdk --config Release
export PATH="$prefix/bin:$PATH"
export CMAKE_PREFIX_PATH="$prefix${CMAKE_PREFIX_PATH:+:$CMAKE_PREFIX_PATH}"
ladybyte --help
```

Windows, in the **Native Tools shell for the selected target** (x86 or x64).
Install Git, Python, Ninja, CMake and MSVC. Ladybyte uses Gvsbuild
2026.12.0's source recipes for a matching
Pango/Cairo/GLib/HarfBuzz/FreeType stack, and ICU if requested. No vcpkg,
manual Meson commands or x64-only GTK archive are needed. The first
configure builds this stack and can take time; later configures reuse it.

The first source build needs network access. CMake verifies the SHA-256 of
the MSYS2 x64 base archive and initializes it under
`<build>/_deps/gvsbuild/msys2-20261216/msys64`. Its local pacman installs
the host tools from the current MSYS2 repositories. Package versions can
change independently of the pinned base. Universal builds reuse these tools
for both targets. A complete prebuilt dependency prefix skips this setup.
### Universal Windows SDK

From ordinary PowerShell on an x64 host with Visual Studio C++ tools and the
sibling LBX checkout, run

```powershell
cmake --preset windows-universal-release
cmake --build --preset windows-universal-release
cmake --install build/windows-universal-release
$env:CMAKE_PREFIX_PATH = "$HOME/SDKs/Ladybyte"
$env:PATH = "$HOME/SDKs/Ladybyte/bin;$env:PATH"
```

The build configures independent x86 and x64 Ninja trees under the universal
build directory. It enables LBX and disables tests. Install into a clean prefix
with `--prefix` to change the destination. The `windows-universal-debug` preset
uses `build/windows-universal-debug` and defaults to `$HOME/SDKs/Ladybyte-debug`.

The root package selects the matching `x86/` or `x64/` SDK from the consuming
MSVC compiler. Each contains its own generated headers, libraries, tools and
runtime dependencies. Use `find_package(Ladybyte CONFIG REQUIRED)` and link
`ladybyte::ladybyte` as usual. The root `bin/ladybyte.cmd` uses the x64 host CLI.

To use an existing MSYS2 installation add `-DLADYBYTE_GVSBUILD_MSYS_DIR=C:/msys64`
to the configure command. To skip Gvsbuild for both targets, supply both
matching dependency prefixes instead.

```powershell
cmake --preset windows-universal-release -DLADYBYTE_WINDOWS_DEPS_ROOT_X86=C:/gtk/x86 -DLADYBYTE_WINDOWS_DEPS_ROOT_X64=C:/gtk/x64
```

### Separate Windows SDKs

To build both targets from ordinary PowerShell on an x64 host, run
`./tools/build-windows.cmd Release` (the default) or
`./tools/build-windows.cmd Debug`. The script uses the active Visual Studio
installation or finds one with vswhere. It builds x86 first and then x64,
stopping on failure. Both builds enable LBX and disable tests.
Install each output to its own prefix, for example after a Release build:

```powershell
cmake --install build/windows-x86-release --prefix "$HOME/SDKs/Ladybyte-x86"
cmake --install build/windows-x64-release --prefix "$HOME/SDKs/Ladybyte-x64"
```

For a single x86 target, initialize the x86 developer shell; for x64, initialize
the x64 shell. Never reuse a build directory configured for the other target.

```powershell
# Set to x86 in the x86 Native Tools PowerShell, x64 in the x64 shell.
$arch = "x86"
$prefix = "$HOME\SDKs\Ladybyte-$arch"
$preset = "windows-$arch-release"
cmake --preset $preset -DLADYBYTE_BUILD_LBX=ON -DBUILD_TESTING=OFF
cmake --build --preset $preset
cmake --install "build/$preset" --prefix "$prefix"
$env:PATH = "$prefix\bin;$env:PATH"
$env:CMAKE_PREFIX_PATH = $prefix
ladybyte --help
```

Check the target compiler with `(Get-Command cl).Source`. The presets fail
early if you use the wrong architecture. Use a short reusable dependency
build directory via `-DLADYBYTE_WINDOWS_DEPS_BUILD_DIR=C:/lbdeps`, or supply
a complete matching prefix via `-DLADYBYTE_WINDOWS_DEPS_ROOT=C:/sdk/gtk-x86`.
Set `-DLADYBYTE_WINDOWS_DEPS_AUTO=OFF` for offline builds with an
existing prefix. `LADYBYTE_GVSBUILD_MSYS_DIR` can point at a nonstandard
MSYS2 installation. Native debug presets use a separate debug text stack;
use a Release SDK for generated projects.

These environment changes last for the shell session. Use
`-DLADYBYTE_LBX_SOURCE_DIR=/path/to/lbx` for another checkout.
The default build without `LADYBYTE_BUILD_LBX` installs the framework,
CLI and lbpack. For LBX applications either enable LBX as above or run
the following separately with the same prefix before building the app.

```sh
cmake -S ../lbx -B build/lbx -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build/lbx --config Release
cmake --install build/lbx --config Release --prefix "$prefix"
```

Use `cmake --install build/sdk --config Release --prefix "/path/to/stage"`
to override the install prefix. Move the entire installation and update shell
paths, then configure a fresh consumer tree. Keep GNUInstallDirs destinations
relative. The default layout has commands in `bin`, headers in `include`,
libraries under `lib`, CMake files, CLI modules, templates and the Web
source payload under `lib/cmake/Ladybyte`, and notices under
`share/licenses/Ladybyte`. The library directory may differ on your system.

### Dependencies and ABI

Use the default static Ladybyte libraries. Shared framework distribution
is unverified. Keep OS, CPU, compiler ABI, CRT and dependency versions
compatible. Use a matching Release configuration for plain MSVC consumers.
Generated MSVC applications use the release CRT with a Release-only SDK.
For automatic Windows dependency builds use the single-configuration Ninja
presets. A prebuilt dependency prefix must match the architecture and
configuration. Build and install configurations to separate prefixes.

Use installed SDL3 and GLM 1.0.3 CMake packages or the framework's
FetchContent fallbacks. Installed native consumers require SDL3's CMake
package. Header-only GLM fetched by Ladybyte is installed with its notice.
The package rediscovers Threads and the C libraries. Missing FreeType,
Zstandard and libuv can be fetched again on non-Windows platforms; Zstandard
and libuv continue to use matching installed packages or CMake source builds
on Windows. Preinstall their development packages for offline use. toml++ 3.4
is needed only to build lbpack. MSVC x86 and x64 SDKs carry the matching
Gvsbuild headers, import libraries, DLLs and notices, including ICU if built.
Generated applications stage these DLLs automatically. For plain CMake apps,
call `ladybyte_copy_runtime_dlls(my_app)` after linking Ladybyte.
Keep dependency licenses with any redistribution.

For ICU formatting add `-DLADYBYTE_BUILD_I18N=ON` to the framework
configure command. For translation add `-DLADYBYTE_BUILD_L10N=ON
-DLADYBYTE_BUILD_L10N_TOOLS=ON`. This includes i18n and builds lbpo.
On Windows the matching Gvsbuild stack supplies ICU and gettext tools.
On other platforms provide ICU 73+, gettext tools (including msgfmt) and
libgettextpo development files. Use ICU_ROOT for a nonstandard installation.
The Linux catalog backend uses Intl when available.

## Plain CMake

No CLI, Python, LBX or manifest is required for this native consumer.

```cmake
cmake_minimum_required(VERSION 4.0)
project(MyApp LANGUAGES CXX)
find_package(Ladybyte CONFIG REQUIRED)
add_executable(MyApp main.cpp)
target_link_libraries(MyApp PRIVATE ladybyte::ladybyte)
```

```cpp
#include <ladybyte/core/events/event_bus.h>

int main() {
    ladybyte::core::EventBus events;
    events.dispatch();
}
```

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$prefix"
cmake --build build --config Release
```

Alternatively use `-DLadybyte_DIR=/path/to/lib/cmake/Ladybyte`.
The aggregate links the base modules. Individual targets in the
`ladybyte::` namespace include core, resources, assets, animation, css,
platform, text, drawing, graphics, ui, ui_declarative and application.
For optional modules request e.g.
`find_package(Ladybyte 0.1 CONFIG REQUIRED COMPONENTS l10n)` and
link `ladybyte::l10n` explicitly. Likewise use `i18n` for formatting alone.

## Generate and manage an application

Run outside the framework tree. The installed command resolves its own
package location. The project keeps the shared LBX Counter, C++ state,
styles and resources together.

```sh
ladybyte create my-application --name MyApp
cd my-application
ladybyte add --platforms windows,mac,linux,android,ios,web
ladybyte remove --platform web
ladybyte add --features i18n l10n
ladybyte remove --features i18n l10n
ladybyte configure
ladybyte check
ladybyte build
ladybyte run
ladybyte clean
ladybyte build --config Release
ladybyte package --config Release
ladybyte add --platform web
ladybyte run --platform web
ladybyte package --platform web --config Release
```

Activate [Emscripten](./Web.md) before the Web run. Stop the loopback
server with Ctrl+C. `new` is an alias for `create`. Use `ladybyte init`
in an existing directory, or `ladybyte new Widgets --template library`.
Generation refuses file collisions. Libraries build and check natively.
Run and package require applications.

The directory, display name, CMake target and reverse-DNS ID are distinct.
Spaces in a display name become underscores in the target. Hyphens become
underscores in the prefixed C++ namespace. Use `--id org.example.myapp`
and `--version 1.2.3` to override defaults. Use ASCII letters and digits
in ID segments, beginning with a letter. Choose an ID you control.

Management accepts comma-separated and space-separated lists, including
`ladybyte add --platform linux mac`. Empty, unknown and duplicate values
fail before writes. Repeated requests preserve existing files. Removing a
target leaves its files, translations and build trees in place. Removing
all targets is valid. Add a target before building again.

### Target selection

| Target | Host and behavior |
| --- | --- |
| windows, mac, linux | Matching host, installed native SDK and Ninja. Shared SDL startup. No foreign desktop compilation. |
| web | Any desktop host with native lbxc and Emscripten. Recompile portable Web sources for Wasm. No native libraries or native localization. |
| android | Scaffold only. Gradle project, manifest and NDK CMake entry under platforms/android. Missing SDLActivity/JNI lifecycle, ABI-specific engine libraries and APK asset access. |
| ios | Native UIKit starter applications on macOS with Xcode. Simulator by default, unsigned device builds with `--device`. |

Adding a target needs no target SDK. The Android scaffold uses Android SDK
35 (ANDROID_HOME), an installed NDK, JDK 17 and Gradle with AGP 8.7.3.
Gradle properties `-Pabi=arm64-v8a -PminApi=26` select its defaults.
See [Android external native builds](https://developer.android.com/studio/projects/gradle-external-native-builds).

### Native iOS starter applications

Install the SDK with LBX enabled. Use macOS with full Xcode, an iOS SDK
and an iOS Simulator runtime. Set `DEVELOPER_DIR` for a custom Xcode location.
The CLI uses the selected Xcode or falls back to /Applications/Xcode.app
when Command Line Tools are selected. The iOS CLI ignores host `LDFLAGS`
and resets the corresponding executable, shared and module linker flags
in its CMake cache on each configure. From a generated application run

```sh
ladybyte add --platform ios
ladybyte build --platform ios
# Boot one iPhone in Simulator before running.
ladybyte run --platform ios
ladybyte build --platform ios --device --config Release
```

Simulator bundles are under `build/ios/Debug` by default. Device bundles
go under `build/ios/Release/device` for the Release command above.
The CLI builds directly from the manifest, including for projects with
older scaffold files. New Xcode presets under `platforms/ios` invoke the CLI
on PATH. The CLI uses Ninja with an iOS 15.0 deployment target.
See [Apple scene management](https://developer.apple.com/documentation/uikit/uiscenedelegate)
and [CMake Apple toolchains](https://cmake.org/cmake/help/latest/manual/cmake-toolchains.7.html).

UIKit owns the window and calls the generated LBX `mountApplication`
entry point. The backend uses vertical panels, labels, buttons and images.
It mounts components once and refreshes text, visibility and enabled
bindings after button actions. Public image URIs use the app bundle.
The backend uses native styling. CSS, dynamic tree reconciliation,
desktop C++ startup code, other widgets, localization, signed device
deployment and IPA packaging are unsupported. The CLI's `check` builds
the bundle. Run `python3 tools/test_ios.py "$HOME/SDKs/Ladybyte/bin/ladybyte"`
with Python 3.11+ to verify both SDK targets and bundled resources.

### Builds and packages

Configure, check, build, run, clean and package accept `--manifest PATH`,
`--platform TARGET` and `--config Debug|Release`. The default is the
enabled native host and Debug, except package defaults to Release.
`--web` is an alternative spelling for `--platform web`.
Check builds the project's check target including translation and resource
processing, then runs registered CTest tests when present. Native CSS
validation occurs at runtime. Clean calls CMake clean for the selected
tree only. A missing cache is a no-op.

The CLI uses `build/<platform>/<config>`. Keep one toolchain per tree.
Use another project-local `paths.build` for a different toolchain.
Old flat build directories are left intact. With CMAKE_PREFIX_PATH set,
use `cmake --preset dev` and `cmake --build --preset dev` or select
`release`, `web` or `web-release` in VS Code CMake Tools. The native
presets use the generating host's name and the default build root.
On another host use the CLI or a local CMakeUserPresets.json. Generated
headers and compile_commands.json are in the binary tree.

Package replaces only `dist/<platform>/<config>/<target>.zip`.
The native ZIP stages CMake's application install tree. For example,
`cmake --install build/linux/Release --config Release --prefix dist/manual`
installs a Linux app without archiving. Keep bin/resources beside the
executable. The ZIP assumes compatible system runtime libraries.
On MSVC the helper stages target runtime DLLs and resolved SDK DLLs.
Check third-party runtime availability and notices before redistribution.
Web packages include the static site with CSS in resources.json.

For development use the checkout's `tools/ladybyte` or set
`LADYBYTE_SOURCE_DIR` to the engine checkout. This explicitly selects
add_subdirectory mode. Set `LADYBYTE_LBX_SOURCE_DIR` for a non-sibling
LBX checkout. Existing source-only projects retain their CMake files.
To migrate, compare with a fresh project and adopt its SDK discovery
block and portable entry points before enabling Web.

## Manifest

The enabled arrays are authoritative. A missing platforms table defaults
to the native host. Missing features use the legacy localization.enabled
boolean (false by default). Management updates that boolean when present.
Use explicit table headers with an enabled assignment for automated edits.
The CLI checks proposed edits with Python tomllib and publishes the manifest
by atomic replacement. It preserves unrelated tables and comments. Run
one writer at a time. Use project-local paths without symlinks.

Enabling l10n adds i18n and seeds a default PO only if no catalog exists.
Remove both together or remove l10n first. Disabling features keeps every
translation. Use [localization tools](../localization/Localization.md) for
catalog maintenance. The starter demonstrates catalog compilation, while
translated UI strings require application translation calls. Features apply
project-wide. Disable native features before building Web.

Paths resolve against the manifest. This example enables two desktop targets and Web. `generated` is a subdirectory of the CMake binary directory.
The source and UI directories hold editable files. Keep packages and
translated files in the build tree. Empty categories and the suggested
`tests`, `ui/views`, and `resources/styles/views` directories are optional.

```toml
[project]
name = "Studio"
id = "com.example.studio"
type = "application"
version = "0.1.0"
description = "A Ladybyte application"

[platforms]
enabled = ["linux", "mac", "web"]

[features]
enabled = []

[paths]
source = "src"
ui = "ui"
resources = "resources"
build = "build"
generated = "generated"

[application]
target = "Studio"
entry = "src/main.cpp"

[lbx]
entry = "ui/App.lbx"
include_paths = ["ui", "src"]

[resources]
config = "resources.toml"

[styles]
global = ["app://styles/main.css"]

[development]
loose_resources = true
hot_reload = true
```

`project.name` is required. Use a reverse-DNS ID when supplied. Type defaults to application. For a library use `type = "library"`
and omit `application.entry`. Game and plugin types are reserved for future
work. The target defaults to the project name. Omit `lbx.entry` for native
projects. One LBX translation unit and all LBXH headers under the UI root
are registered automatically. Keep LBX sources and include roots under the
CMake source directory. Use normal CMake target commands for other C++
sources and external C++ headers. Resource paths must agree with the
[resource configuration](../resources/Resources.md), which owns all
package settings. Empty optional packages emit no new archive.

```cmake
cmake_minimum_required(VERSION 4.0)
project(Studio LANGUAGES C CXX)
set(LADYBYTE_BUILD_LBX ON CACHE BOOL "")
add_subdirectory(external/ladybyte ladybyte EXCLUDE_FROM_ALL)
add_executable(Studio src/application.cpp)
ladybyte_configure_project(TARGET Studio MANIFEST ladybyte.toml)
```

The helper adds the application entry if absent, links the aggregate,
generates `<ladybyte/project.h>`, invokes the existing translation and
packaging helpers and installs an executable and external files in
`bin` and `bin/resources`. Use a separate binary directory per package set.
For cross compilation supply `LADYBYTE_HOST_LBXC` and pass
`HOST_TOOL /absolute/path/to/lbpack` to the helper. External content changes
update the archive. Catalog membership, policies and embedded bytes can
change generated C++ and require a relink.

## Runtime

The template creates the manager and application, registers decoders,
sets a private extraction root and initializes the generated bundle beside
the executable using SDL's application base path. The catalog controls
startup work. Each new window has its own style context. Call the generated
example's `initializeStyles` to bind resources, register project sheets in
list order and mount the root. The host measures and paints in its event loop.

Both development settings default to false and are enabled only in Debug.
Loose mode uses lbpack's private build-tree index to map authorized package
entries to directory providers under the normal mount and loading policies.
Rebuild when adding or removing entries. Only use trusted build outputs.
The installer excludes that index, source files and TOML. Production uses
the generated catalog and embedded bytes plus any installed LBP archives.
See [external styles](../ui/ExternalStyles.md) and the
[project recipe](../../cookbook/Projects.md).

[API Reference · application::Application](api:application::Application)
