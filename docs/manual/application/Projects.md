# Ladybyte projects

## Generated feature lab

A new application created by `ladybyte create` is a testable feature gallery.
Use Home, Back and Next to move between pages. It keeps shared reactive
values when moving between common pages and exercises semantic containers,
metadata, CSS and scoped resource styles, images, text editors, toggles,
ranges and large choice lists. The SDL page additionally exercises native
pickers, scrollbars, canvas, menu, focus, overlays and navigation. The
other renderers explicitly identify those unsupported APIs instead of
compiling unavailable widgets. Native-specific probe state is local to
that page. Application generation is unchanged in its CLI/manifest/build
workflow; library generation retains the small starter.

Use the same generated project with `ladybyte run --platform mac --backend appkit`,
`ladybyte run --platform mac --backend sdl`, or `ladybyte run --platform web`
after enabling the corresponding target. The Web entry calls the same
`mountApplication(Context&)` as native. Try narrow and wide window sizes,
focus traversal, scrolling, changing a value and returning to a page.
The gallery tracks the capabilities on this branch; features developed
on independent branches (e.g. broader CSS or Material styling) are not
claimed until integrated.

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
The iOS, AppKit, Web and Android source payloads always include the selected
GLM headers and complete public UI headers, even if the host originally
found GLM through a system package manager. Cross builds do not need to
find or link the host GLM package. Reinstall the SDK after changing the
framework before rebuilding a generated application.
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
| windows, linux | Matching host, installed native SDK and Ninja. Shared SDL startup. No foreign desktop compilation. |
| mac | Matching host, installed SDK and Ninja. SDL is the default until AppKit reaches parity; opt in with `--backend appkit`. |
| web | Any desktop host with native lbxc and Emscripten. Recompile portable Web sources for Wasm. No native libraries or native localization. |
| android | Shared native SDL UI. The CLI cross-compiles with NDK r30+ and packages a Gradle APK. Android API 28+, ARMv7, ARMv8 and x86-64. Device behavior still needs validation. |
| ios | Native UIKit starter applications on macOS with Xcode. Simulator by default, unsigned device builds with `--device`. |

Adding a target does not require the target SDK until configure/build.

### Startup splash screens

A project's optional `[splash]` table configures the startup surface
independently of the normal resource catalog. Existing projects keep their
current behavior until enabled.

```toml
[splash]
enabled = true
background = "#EDEBDD"
foreground = "#630000"
image = "resources/images/splash.png"
web_video = "resources/video/splash.webm"
progress = true
```

All assets are project-relative, regular files. The optional PNG is
limited to 2 MiB and 2048 × 2048 pixels. The optional WebM is limited to
32 MiB and is used only on Web. Choose an opaque background and a
square logo with safe margins for Android's icon mask. Omit the video
or image for a plain loading surface. `progress = false` hides the
indicator, not the splash. Startup assets are deliberately available even
before the application's resource packages are mounted.

| Host | Initial presentation | Live loading feedback |
| --- | --- | --- |
| Windows | Independent Win32 splash window, regardless of the application renderer. | Native common-controls progress bar and label. |
| macOS (AppKit or SDL) | A centered borderless native AppKit NSPanel, with a native image and label. | Native NSProgressIndicator; the main window replaces the panel after the initial render/mount. |
| Linux | A native GTK 4 or GTK 3 window when the toolkit and graphical display are available. | Native GtkProgressBar and label; no mandatory GTK build dependency. |
| SDL fallback | Only when a native startup surface cannot be created. | A startup view in the application window; handed off to the real root. |
| Android 28–30 | A platform starting theme with a static centered image and background. | The existing Activity returns to its normal theme and shows a native Android image, ProgressBar and TextView overlay. |
| Android 31+ | Android's system splash screen using windowSplashScreenBackground and the configured static icon. No additional launcher Activity. | The same native Android overlay; the OS splash itself cannot display arbitrary live progress. |
| iOS/iPadOS 15+ | An Xcode-compiled launch storyboard, with a named image in a launch asset catalog. | A separate native UIKit view with UIActivityIndicatorView or UIProgressView; removed after mount. |
| Web | HTML poster or an optional muted, looping, inline WebM, presented before Wasm starts. | A real HTML progress element; initially indeterminate, with exact reported fractions once application code is running. Reduced-motion preferences and video playback failure use the static fallback. |

Report only work that the application actually measured:

```cpp
#include <ladybyte/ui/startup.h>

using namespace ladybyte;
startup::reportIndeterminate("Preparing models…");
startup::reportProgress(0.0, "Opening dictionary");
startup::reportProgress(0.65, "Loading dictionary");
startup::reportProgress(1.0, "Dictionary ready");
```

The fraction is in [0,1], where zero is empty and an unspecified fraction
means indeterminate activity. Do not estimate progress from elapsed time.
Calls outside an active startup session are harmless. Report from the
main/UI thread; synchronous work that blocks the host's UI loop cannot
animate continuously. The generated Web and native Apple entry points
dismiss the splash when the initial application is mounted; the generated
SDL-backed entry prefers native presentation, then keeps it through resource preparation and the first rendered frame. For long
operations after mount, show normal application UI progress; an extended
asynchronous startup hold/finish contract is a follow-up.

For an existing SDL application's custom main, explicitly opt in to the
native-first startup controller before initializing expensive resources. The installed
CMake project helper generates the splash configuration header.

```cpp
#include <ladybyte/application/splash.h>
#include <ladybyte/splash_config.h>

ladybyte::application::Application app;
const auto& bg = ladybyte::project::splash::background;
const auto& fg = ladybyte::project::splash::foreground;
if (ladybyte::project::splash::enabled) {
  ladybyte::application::SplashScreen screen(app, {
    {bg[0], bg[1], bg[2]}, {fg[0], fg[1], fg[2]},
    ladybyte::project::splash::image, ladybyte::project::splash::progress
  });
  // Initialize resources; report actual completed work when known.
  ladybyte::startup::reportIndeterminate("Loading resources…");
  auto& host = screen.prepareWindow();
  // Mount the application's root in host.ui().
  if (auto result = host.renderIfNeeded(); !result)
    throw std::runtime_error(result.error());
  screen.finish();
}
// For splash-disabled projects, create the application window normally.
// Run the application event loop.
```

The iOS launch storyboard has no executable application code (Apple
requires a static, adaptive launch UI); Android 12+ controls the first
system splash and icon masking. See the official
[Apple launch-screen guide](https://developer.apple.com/documentation/xcode/specifying-your-apps-launch-screen)
and [Android splash-screen guidance](https://developer.android.com/develop/ui/views/launch/splash-screen).
The Web video is an optional presentation only; it is not used as a loading
timer and the application never waits for it to finish.

### Native Android applications

Android uses the same native Ladybyte widgets, context, events, focus, CSS,
Cairo drawing and LBX translation as the desktop targets. LadybyteActivity extends SDLActivity to support legacy Android safe-area updates on API 28/29. SDLActivity runs
the generated application's `SDL_main`; Java is only the SDL Android host.
The application does not need a separate UIKit/DOM-style Android widget API.

Install the Ladybyte host SDK with LBX and lbpack (or build both native host
tools separately). Android uses a distinct cross-compiled SDK source payload
installed alongside the desktop archives, not the desktop archives themselves.

Install:

- Android SDK API 35 or newer, build-tools 35.0.0 or newer (36.0.0+
  for AGP 9), and platform-tools for device deployment.
- NDK r30 or newer, CMake 4.0+, Python 3.11+, and JDK 17–27
  (the CLI selects a Gradle version compatible with the detected JDK). No global Gradle installation is required.
- Git and a native C/C++ toolchain for build-time generators. Initialize the
  host compiler environment first (including its make utility on macOS/Linux).
  Ninja, pkg-config/pkgconf and gperf on PATH are optional.

Set `ANDROID_HOME` (or `ANDROID_SDK_ROOT`) for a custom SDK location.
Otherwise the CLI checks standard Android Studio SDK locations (including
`~/Library/Android/sdk` on macOS) and installed command-line tools.
Set `ANDROID_NDK_HOME` only if you need to choose a particular compatible NDK.
Missing SDK errors list the paths and platform directories actually inspected.
The CLI uses `LBX_HOST_COMPILER` and `LADYBYTE_HOST_LBPACK` if explicitly
provided; otherwise it finds the host SDK tools or searches PATH.
Set `LADYBYTE_LBX_SOURCE_DIR` when using a source-tree lbxc without installed
LBX CMake helpers. On a source checkout set `LADYBYTE_SOURCE_DIR` to its root.
For Android the CLI passes the native compiler and its exact
`LADYBYTE_LBX_FUNCTIONS` path to the SDK project helper, which loads the
host helper directly. No target LBX package or Android LBX library is
needed, including for projects generated with earlier CMake templates.
The project helper also loads the SDK's resource CMake helper directly and
uses the installed native `lbpack` to build resources for the APK.
If an earlier application template did not add Ladybyte's Android source
tree, `ladybyte_configure_project` now prepares the native Ladybyte, resource
and shared SDL targets for the selected ABI itself. New templates use the
same idempotent `ladybyte_prepare_android()` helper; no desktop archives are
linked into Android.

The manifest's native C++ `application.entry` is adapted to SDLActivity's
exported `SDL_main(int, char**)` after LBX mirroring. Both `int main()` and
`int main(int, char**)` (or an existing `SDL_main`) are accepted; explicitly
return an integer, as required by SDL's renamed entry convention. This
also fixes older projects whose C++ main did not include SDL_main.h.
The CLI checks the dynamic symbol table of each ABI's libmain.so with the
NDK's llvm-nm before packaging, rather than installing an app that exits
because SDL cannot locate its entry point.

```sh
ladybyte create AndroidProbe
cd AndroidProbe
ladybyte add --platform android
ladybyte check --platform android
ladybyte run --platform android
ladybyte package --platform android --config Release
```

All three ABIs are built by default: `armeabi-v7a`, `arm64-v8a`, and
`x86_64`. To develop or test one ABI, pass `--abi arm64-v8a`; repeat
`--abi` to select more than one. NDK CMake trees and compile commands are
separate under `build/android/<config>/<abi>`. The CLI clones pinned libuv
and zstd sources once into `build/android/dependencies/native-sources`,
verifies the checked-out revisions, and passes those source paths to every
ABI and configuration. CMake does not fetch or update those repositories
during regeneration. Each ABI still compiles its own target libraries.
The shared source cache survives normal clean and CMake reconfiguration.
Gradle packages the staged
native targets and the Java sources of the same SDL 3.2.0 checkout. The
default minimum is Android API 28 (Android 9), because the text stack uses
Android's built-in iconv. The CLI discovers the newest installed complete
Android SDK platform at API 35 or higher, including major/minor directory
names such as `android-37.0` and `android-36.1`, and the newest installed
NDK at r30 or higher (unless `ANDROID_NDK_HOME` explicitly selects one).
An SDK containing only API 36 or 37.0 does not need API 35 installed.
Nonzero minor releases use the expanded Gradle compile SDK DSL.
It selects the latest compatible installed build-tools, including zipalign,
and uses that same selection for APK verification. Partially installed
platforms, preview codenames and incomplete NDK/build-tools directories are
not selected. Gradle stages the detected NDK revision, not a pinned NDK
version. Native CMake reconfigures its compiler when the selected NDK changes.

The compile SDK follows the selected platform; the app's target SDK remains
35 to avoid implicitly changing Android runtime behavior and permissions.
The installed Ladybyte SDK includes the official Gradle Wrapper bootstrap,
`gradlew`, `gradlew.bat`, and its license. The CLI uses the wrapper in the
staged packaging project, independent of any globally installed Gradle.
It selects the compatible, pinned Gradle distribution and Android Gradle
Plugin for the detected API. Baseline versions for JDK 17–22:

| Compile SDK | Gradle Wrapper | Android Gradle Plugin |
| --- | --- | --- |
| 35 | 8.9 | 8.7.3 |
| 36.0 | 8.11.1 | 8.9.1 |
| 36.1 | 8.13 | 8.13.0 |
| 37.0 | 9.3.1 | 9.1.1 |
| 37.1 | 9.5.0 | 9.3.1 |
| 37.2 | 9.6.0 | 9.4.0 |

The CLI detects the Java runtime selected by `JAVA_HOME` or PATH and raises
the pinned Gradle version when necessary (Java 23: at least 8.13;
Java 24: 8.14.9 or later; Java 25: 9.3.1 or later; Java 26: 9.5.0 or later;
Java 27: 9.9.4). Java 25 with an older compile SDK selects AGP 9.1.1.
Java 26–27 selects AGP 9.2.1 or later and requires build-tools 36.0.0 or
newer. AGP 9.2 includes the upstream fix for the JDK 26+ Android system
module image transform ([Google issue 486844145](https://issuetracker.google.com/issues/486844145));
a newer Gradle alone cannot fix it. The CLI keeps the selected host JDK
for both Gradle and Java compilation. The minimum app API and target API stay unchanged.
See the [Gradle Java compatibility matrix](https://docs.gradle.org/current/userguide/compatibility.html).
Java 28+ is rejected until a supported Gradle release is selected.

The wrapper verifies the downloaded distribution's published SHA-256 checksum
and caches it in Gradle User Home. The first build needs an internet
connection; later builds reuse the cached distribution. No Gradle binary
distribution is bundled in Ladybyte. Newer SDKs are discovered without a hard
maximum, but future API levels may require updating this compatibility table.
See the [official compatibility matrix](https://developer.android.com/build/releases/about-agp)
and [Gradle Wrapper documentation](https://docs.gradle.org/current/userguide/gradle_wrapper.html).

The initial build compiles the target Pango/Cairo, GLib, HarfBuzz, Fontconfig,
FreeType and their transitive libraries from pinned, checksummed Meson wraps
under `build/android/dependencies`, with separate prefixes per ABI.
The SDK provides a Meson bootstrap: it downloads the official, pinned
Meson 1.10.1 Python wheel, verifies its SHA-256, preserves its license and
extracts it under `build/android/dependencies/host-tools`. Later builds
reuse that private cache. No system Meson or `pip install meson` is needed;
the first download needs internet access to [PyPI](https://pypi.org/project/meson/1.10.1/).
The Android CLI also provisions missing host tools under the same cache.
It downloads the official Ninja 1.13.1 executable for the host, builds
pkgconf 2.5.1 and GNU gperf 3.3 from verified upstream source on macOS and Linux,
or downloads the native Windows x64 host tools and their required runtime DLLs
from the official MSYS2 package repository (no MSYS2 installation).
Downloads have pinned SHA-256 hashes and license notices are retained.
The CLI passes these exact tools to Meson and CMake and adjusts only the
child processes' PATH. Existing PATH tools are reused. The Android target
libraries are still built from source; host tools never enter the APK.
It also builds SDL, libuv and Zstandard from source; host tools are not
cross-compiled. The Meson recipe requires a development machine with native
C/C++ build tools for code generators, even though its libraries use
the NDK. Override with `LADYBYTE_ANDROID_DEPS_ROOT` only if you have already
source-built all selected ABI prefixes, containing PIC static libraries and
`<abi>/lib/pkgconfig/pangocairo.pc` (Pango 1.56+), pangoft2, harfbuzz,
fontconfig and freetype2 metadata. Do not mix host libraries or API levels.
`LADYBYTE_ANDROID_SDL_SOURCE` may point to a local SDL release-3.2.0 source
checkout. `LADYBYTE_ANDROID_JOBS` controls parallel text dependency builds.

Resources use the same `app://` and `builtin://` APIs. Non-embedded archives
are packaged under APK assets/resources and mounted as seekable streams, with
no full extraction required. The native font map reads Android system fonts
and supports the existing packaged-font registration. Loose-resource hot
reload is disabled for APK builds.

The CLI stages packaging from the SDK templates in its own build directory;
project platform scaffolds are preserved but custom Gradle or manifest edits
are not yet consumed by the CLI. For applications generated before Android support,
update their root CMakeLists.txt to create a shared library for Android and
select the native source SDK, and update the SDL entry point to include
SDL_main.h on Android and call `assets::applicationResourceDirectory(bundle)`
as in the current [project template](https://github.com/noon-in-jar/ladybyte/tree/main/tools/project).
An existing project that uses the old desktop-only bootstrap must migrate
those files before building for Android.

Debug APKs are signed by Gradle; `run` installs on one connected device or
emulator. Release APKs are unsigned and must be signed separately. APKs are
under `build/android/<config>` or `dist/android/<config>` after package.
Native localization, signed release distribution, multi-window desktop
behavior, mobile safe-area and lifecycle/input edge cases, and Android
accessibility traversal need further work. Cross-compilation and APK checks
are not substitutes for device tests. Review the licenses and redistribution
requirements of the statically linked dependency stack before distribution.

Run `python3 tools/test_android.py` for the host-side ABI and packaging
regression checks. With an installed host SDK and all build prerequisites,
`python3 tools/test_android_build.py /path/to/ladybyte` builds an APK
containing the same imperative and LBX test forms used by desktop.

See [SDL Android hosting](https://wiki.libsdl.org/SDL3/README-android) and
[Android CMake toolchains](https://developer.android.com/ndk/guides/cmake).

### Native macOS AppKit applications (experimental)

The new AppKit adapter shares the portable C++ widget models, declarative
State and keyed LBX reconciliation with UIKit and Web. It does not link
SDL, Pango or the desktop renderer. The existing macOS SDL backend remains
the default until the AppKit slice reaches parity; games and custom-rendered
applications can explicitly choose `--backend sdl`. The AppKit path uses a
separate build directory and does not change existing desktop presets.

Use a current macOS SDK (full Xcode or matching Command Line Tools) and
CMake 4+, Ninja, Python 3.11+ and the updated installed SDK with host `lbxc`.
The deployment target is macOS 13; Liquid Glass and refreshed native controls
require a compatible newer OS and SDK. From an application with `mac` enabled:

```sh
ladybyte build --platform mac --backend appkit
ladybyte check --platform mac --backend appkit
ladybyte run --platform mac --backend appkit
ladybyte clean --platform mac --backend appkit
# Existing game/custom-rendering path:
ladybyte run --platform mac --backend sdl
```

The AppKit builder creates an ad-hoc-signed `.app` bundle at
`build/mac/Debug/appkit/<target>.app` (`Release` for `--config Release`) and
packages public assets and styles under `Contents/Resources`. It compiles
`mountApplication(Context&)` from the same project-local LBX entry and/or C++
files under the UI root, like iOS. `check` checks the bundle and signature;
`run` launches the native app and waits for it to close. SDK source installs
include the AppKit adapter and shared Apple LBX source-generation helper.
Direct root CMake presets still select the existing SDL backend; AppKit is
selected through the CLI during this stage. AppKit packaging and native
localization are not yet available through the CLI.

Supported: Element (imperative base), Panel, Toolbar, Label, Button, Image,
CheckBox, RadioButton, Switch, Slider, ProgressBar, SpinBox, Separator,
TextInput, TextArea, ComboBox, Select, ColorPicker, DatePicker, semantic forms, fieldsets, legends, outputs and meters. Unsupported widgets still fail explicitly; see the [controls reference](../ui/Controls.md) for platform support.
A generated sample is available via `tools/test_macos.py <path-to-ladybyte>
--run` on a Mac. It exercises native buttons, determinate zero progress, sliders,
fractional SpinBox steps, decimal input, silent programmatic resets, disabling
controls, toggles, keyed reordering, visibility and authored CSS. The native window is resizable in both axes. The frame-based safe-area
host fits content to the actual clip-view width, remeasuring if a native
vertical scrollbar changes the available space. It measures real native control
sizes to avoid oversized toolbars or child constraints locking the window width. Native CSS media queries, navigation,
nested portable scrolling APIs, focus scopes and
glass material CSS remain future stages. Shared [viewport metrics and safe areas](../ui/Context.md#responsive-viewport-and-safe-areas) are supported. See [AppKit CSS](../ui/Styles.md#appkit-css-foundation).

On macOS 26+ with the supporting SDK, buttons inside a Toolbar use the
native glass bezel. Ordinary buttons, toggles, sliders and NSProgressIndicator
retain the OS's standard control styles. The Toolbar is a local native stack,
not yet a window NSToolbar. Do not expect every control (such as a progress
indicator) to use glass when the system's design calls for a different style.
No glass-like material is recreated in the SDL or CSS renderer.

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

UIKit owns one scene and calls the application's `mountApplication(Context&)`
entry point on the UI thread. The adapter now uses the same portable
imperative widgets, typed events, reactive state and keyed LBX reconciliation
as Web, rather than a separate one-shot description renderer. The native
desktop and Android implementations share the same public UI contracts.

The UIKit adapter implements Element, Panel, Toolbar, Label, Button, Image,
CheckBox, RadioButton, Switch, TextInput, TextArea, Slider, ProgressBar,
SpinBox, Separator, ComboBox and Select,
including programmatic child insertion/removal/reordering, panel direction
and spacing, IDs, visibility, enabled ancestry, click events, image fitting,
boolean bindings, sibling-local radio grouping, UTF-8 text bindings and
validation, numeric ranges/events, single-choice selection and anchored
popups, and public `app://`/`builtin://`
resources. Toggle programmatic setters are silent; a native button or switch
action routes through the shared CheckedChanged event. UIKit uses
point-based Auto Layout and the safe area; native accessibility labels and identifiers are projected.
UIKit now evaluates a basic CSS subset through the shared native parser
and value model: manifest global sheets, relative bundled `@import`,
LBX scoped sheets, simple selectors, inline colors, sizing, padding,
margin, gap, typography and uniform solid borders/radii. The CLI packages
raw public stylesheet bytes and the manifest's global URI list. See
[UIKit CSS](../ui/Styles.md#uikit-css-foundation) for unsupported properties
and warnings. SDL-only widgets not in the portable set remain unavailable.

Both entry styles use the same Context and its lifetime. For imperative
code, place a C++ source in the manifest's UI directory and define
`mountApplication` in the generated project namespace; if there is no LBX
translation unit, remove the `lbx.entry` field rather than provide a second
entry point. For example, for an application named MyApp:

```cpp
#include <ladybyte/ui.h>

namespace project_MyApp {
  void mountApplication(ladybyte::ui::Context& context) {
    using namespace ladybyte::ui;
    auto& panel = context.createElement<Panel>(Orientation::Vertical, 12);
    panel.setCss("background:#EDEBDD; padding:12px; gap:8px");
    panel.createElement<Label>("Hello from Ladybyte").setCss("color:#810100; font-weight:bold");
    panel.createElement<Image>().setSource("app://images/background.png");
    auto& toolbar = panel.createElement<Toolbar>();
    toolbar.createElement<Button>("Play");
    toolbar.createElement<CheckBox>("Remember", true);
    panel.createElement<Switch>("Power", true);
    auto& input = panel.createElement<TextInput>();
    input.setPlaceholder("Username");
    input.setMaxLength(30);
    auto& progress = panel.createElement<ProgressBar>();
    progress.setRange(0, 100);
    progress.setValue(0);
    auto& output = panel.createElement<Select>(std::vector<std::string>{"Mono", "Stereo"});
    output.setSelectedIndex(0);
  }
}
```

The same Context accepts LBX content in the generated `.lbx` entry:

```cpp
#include <ladybyte/ui/declarative.h>
#include <ladybyte/ui.h>

namespace project_MyApp {
  void mountApplication(ladybyte::ui::Context& context) {
    using namespace ladybyte::ui::declarative;
    setContent(context, <Panel css="background:#EDEBDD; padding:12px; gap:8px">
      <Label css="color:#810100;font-weight:bold">Hello from Ladybyte</Label>
      <Image source="app://images/background.png" alt="Cover" />
      <Toolbar><Button>Play</Button><CheckBox checked>Remember</CheckBox></Toolbar>
      <Switch checked>Power</Switch>
      <TextInput placeholder="Username" maxLength={30}/>
      <ProgressBar value={0}/>
      <Select items={std::vector<std::string>{"Mono", "Stereo"}} selectedIndex={0}/>
    </Panel>);
  }
}
```

The shared stage uses one active imperative or declarative root; defer
structural mutations until an event callback returns. Reactive updates flush
after UIKit button, switch, editor, numeric or dropdown actions or explicit `Context::update()`. Host
startup, rendering and app resources remain backend-specific. Advanced CSS,
layout behavior, scrolling, additional UIKit controls, localization, signed
device deployment and IPA packaging remain separate work.

The CLI's `check` builds the bundle. Run `python3 tools/test_ios.py "$HOME/SDKs/Ladybyte/bin/ladybyte"`
with Python 3.11+ on a Mac with Xcode to verify both SDK targets, the shared
LBX and imperative entry points, and bundled resources. The portable lifecycle
tests can run on Linux with CMake and a host lbxc:

```sh
cmake -S modules/ui/portable/tests -B build/portable-ui -DLBX_HOST_COMPILER=/path/to/lbxc
cmake --build build/portable-ui
ctest --test-dir build/portable-ui --output-on-failure
python3 tools/test_ios_host.py
```

Those tests exercise the common C++ logic, including toolbar and toggle
state, radio exclusivity, text validation/bindings, numeric projection,
range edits, retained handles, selection state and 25,000-item picker
geometry/projection, CSS cascade and value evaluation, and event guards,
with a test projection, not UIKit.
An actual Xcode build and simulator or device test is still required for this
UIKit slice. For the editor smoke test, verify Return submission, a rejected
validator/length edit preserving the old value and selection, paste and
multiline LF normalization, an IME commit emitting exactly once, secure
copy/cut, read-only selection, disabled focus, wrapping/scrolling, hardware
Tab and Ctrl/Command+Return, and VoiceOver labels. For numeric controls,
check step snapping, a distinct final slider commit, zero/minimum and
maximum progress fills, SpinBox decimal rejection, clamp/relative steps,
and horizontal/vertical separator layout. For dropdowns, verify opening
above/below within the safe area, stable surrounding layout, scrolling
a 25,000-item list with cell reuse, selection/keyboard/focus behavior,
closing on outside tap, item replacement or ancestor disable/hide,
rotation, safe areas and scene deactivation. For CSS, check UIKit layout
and colors/fonts, the border box including padding, clearing/reapplying
inline rules without losing focus, scoped boundaries, and bundled imports.
UIKit runtime has not been
verified by the portable tests.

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

An optional `[icons] image` setting accepts one square, non-interlaced,
8-bit RGB or RGBA PNG up to 4096 pixels per side. Ladybyte generates platform
containers and sizes from this fallback without third-party image tools.
Platform keys override it when a project has artwork already prepared in the
native format:

```toml
[icons]
image = "resources/icons/app.png"
windows = "resources/icons/windows.ico"
mac = "resources/icons/AppIcon.icns"
linux = "resources/icons/linux.png"
android = "resources/icons/android/res"
ios = "resources/icons/ios/AppIcon.appiconset"
web = "resources/icons/favicon.ico"
```

Every platform override is optional. Paths are relative to the manifest,
must exist inside the project, and cannot use symbolic links. An explicitly
invalid or missing override is a configuration error, not a reason to silently
ignore the developer's artwork. When a platform override is omitted, its
assets are generated from `image` if provided; when neither is configured, the
platform's default launcher behavior is unchanged.

| Target | Native override |
| --- | --- |
| Windows | `.ico` executable icon |
| macOS | `.icns` bundle or desktop icon |
| Linux | `.png` installed desktop icon |
| Android | Native `res` directory containing `mipmap*/ic_launcher` raster or XML resources |
| iOS | `AppIcon.appiconset` directory, including `Contents.json` and its referenced images |
| Web | Native `.png` or `.ico` favicon |

For Android, the complete configured resource tree is overlaid on the generated
packaging project's resources, not copied into the editable platform source
tree. This preserves density qualifiers, adaptive icons, animated drawables,
animators, and native launch-theme XML (including matching splash-resource
paths such as `values-v31/ladybyte_splash.xml`). The application's resources
must be valid together, and the launcher resource must be named
`@mipmap/ic_launcher`. A native iOS catalog retains its appearance variants
and metadata and is staged afresh on each build. Web uses the configured
favicon; with a native ICO and fallback PNG, the latter supplies the PWA and
touch-icon sizes, without replacing the native favicon. Without a PNG, an
ICO-only Web override emits only the favicon. Transparent pixels are preserved
in generated PNGs. Icon packaging is a build-time step for Debug and Release,
not loose-resource hot reload; rebuild after changing native icon or splash assets.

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

[icons]
image = "resources/icons/app.png"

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
projects. The LBX translation unit (when present), all LBXH headers and
C++ translation units (`.cpp`, `.cc`, `.cxx`) under `paths.ui` are registered
automatically on desktop, Android and Web, just as on iOS. An explicitly
registered UI source is not added a second time. New or removed UI files
are detected on the next configure/build. Keep build artifacts outside
this directory, and keep platform-specific/conditionally compiled sources
outside the shared UI directory. Keep LBX sources and include roots under
the CMake source directory. Use normal CMake target commands for other C++
sources and external C++ headers. Use `.cpp` or `.cc` for C++ files that
quote sibling `.lbxh` headers: LBX 0.1 mirrors these suffixes into the
translated tree. `.cxx` files can include generated LBX headers via the
configured include directories (`#include <...>`). Resource paths must agree with the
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

### Persistent user storage

Ladybyte provides a local SQLite database through `<ladybyte/storage.h>` on
Windows, macOS (SDL or AppKit), Linux, Android, iOS and Web. The installed
SDK exports `ladybyte::storage`; generated projects link it automatically.
Each database is scoped to the project's reverse-DNS application ID and its
lowercase name. Use separate database names for independent learner profiles
if needed. There is no network connection, server synchronization or account
authentication built into this module.

| Target | Persistence |
| --- | --- |
| Windows, macOS, Linux | Per-OS-user application data directory, with a private database subdirectory. |
| Android and iOS | App sandbox's persistent application-data directory; no shared storage permission needed. |
| Web | The same SQLite source compiled to WebAssembly, with durable SQLite snapshots in IndexedDB scoped to the browser origin, app ID and database name. |

Application code uses the same API. The callbacks may complete immediately
on native and asynchronously on Web; keep reactive state or a shared model
alive for pending operations rather than capturing a short-lived reference.

```cpp
#include <ladybyte/storage.h>
#include <ladybyte/project.h>
#include <array>
#include <iostream>

using namespace ladybyte::storage;
void saveVocabulary() {
Database::openUser(ladybyte::project::id, "learner", [](Result<Database> opened) {
  if (!opened) { std::cerr << opened.error().message; return; }
  auto db = std::move(*opened);
  auto schema = db.execute("CREATE TABLE IF NOT EXISTS vocab "
                           "(word TEXT PRIMARY KEY, meaning TEXT NOT NULL)");
  if (!schema) { std::cerr << schema.error().message; return; }
  const std::array<Value, 2> params{std::string("lernen"), std::string("to learn")};
  auto write = db.execute("INSERT OR REPLACE INTO vocab VALUES (?, ?)", params);
  if (!write) { std::cerr << write.error().message; return; }
  db.flush([](Result<void> saved) {
    if (!saved) std::cerr << saved.error().message;
    else std::cout << "Saved durably\n";
  });
});
}
```

Use `query("SELECT ...", parameters)` to read rows; each column contains its
name and a typed value (NULL, signed 64-bit integer, double, UTF-8 string or
binary blob). `execute()` accepts exactly one SQL statement and binds values
without interpolating application or user input into SQL. Use `BEGIN`,
`COMMIT` and `ROLLBACK` for transactions, `PRAGMA user_version` for schema
migrations and FTS5 for local vocabulary and lesson search. Extension loading
and attaching arbitrary databases are disabled. `Database::memory()` is
intentionally ephemeral and suitable for tests.

On native, SQLite commits persist to the app data directory. On Web, call
`flush()` after finishing a transaction and wait for its callback before
indicating a durable save. A successful flush commits an immutable database
snapshot in one IndexedDB read/write transaction. A stale snapshot from another
connection or browser tab returns `ErrorCode::Conflict`; reopen and reconcile
changes instead of overwriting them. Unavailable storage, quota exhaustion and
oversized snapshots return errors, not a silent memory fallback. Web uses a
64 MiB snapshot limit and in-memory temporary files; large media belongs in
a separate media-storage feature. Browser site-data clearing, private browsing,
eviction, or uninstalling a native app can remove data. This is local storage,
not encrypted credential storage or backup.

The generated FeatureLab's **User storage** page saves and loads a text value
through this API, allowing verification across app restarts or browser reloads.

The SDK includes the verified [SQLite amalgamation](https://sqlite.org/amalgamation.html)
as source for every cross-target ABI. Web persistence is implemented with
[IndexedDB](https://developer.mozilla.org/en-US/docs/Web/API/IndexedDB_API)
rather than exposing browser-specific database APIs to LBX or C++ callers.
