# Browser applications

The opt-in web target runs C++23 in WebAssembly and maps [LBX](../lbx/Language.md)
to HTML controls. The Counter project in `examples/web` shares its component
headers, translation unit, and C++ entry point with the desktop build.

## Generate a project

[Install Ladybyte with native LBX](./Projects.md) on the host.
The CLI checks `EMSCRIPTEN_TOOLCHAIN_FILE` first, then `EMSDK`. With
both unset it looks beside `emcc` on PATH and tries `em-config EMSCRIPTEN_ROOT`
for wrapper installations. For a custom layout, set `EMSCRIPTEN_TOOLCHAIN_FILE`
to the absolute path of `cmake/Modules/Platform/Emscripten.cmake`.
Invalid explicit settings fail so you can correct or unset them.

```sh
ladybyte create my-application --name MyApp
cd my-application
ladybyte add --platform web
ladybyte check --platform web
ladybyte run --web --port 8000
ladybyte package --platform web --config Release
```

Stop the server before the last command. Extract
`dist/web/Release/MyApp.zip` to an empty directory and serve it over HTTP.
The starter uses the same LBX component and state on both targets.
The installed package compiles its Web source payload with Emscripten.
Use a native 0.1.x lbxc and its LBXFunctions.cmake in the same SDK,
or set LBX_HOST_COMPILER and include the LBX prefix in CMAKE_PREFIX_PATH.
Web excludes native libraries. The portable Core event implementation is
compiled for wasm32 alongside the Web adapter; it shares the widget types,
layout values and typed event payloads in `<ladybyte/ui/contract.h>` with
the native UI module. This is a common foundation, not yet full widget
or imperative API parity. Requests for native i18n or l10n fail.
With EMSDK and CMAKE_PREFIX_PATH set, the direct equivalents are
`cmake --preset web` and `cmake --build --preset web`.

## Source builds with installed LBX

For a source checkout without a sibling LBX directory, point
`CMAKE_PREFIX_PATH` at a native LBX installation or a Ladybyte SDK built
with LBX. Web builds use its host compiler and CMake functions only.
From the Ladybyte checkout, in an activated Emscripten shell:

```sh
emcmake cmake -S examples/web -B build/web-example -G Ninja -DLADYBYTE_WEB=ON -DCMAKE_PREFIX_PATH="$HOME/SDKs/Ladybyte"
cmake --build build/web-example --target Counter
```

If only a native compiler build is available, set `LBX_HOST_COMPILER` to
the executable and `LADYBYTE_LBX_SOURCE_DIR` to its source checkout.
Use separate build trees for the native SDK and Web. Enabling
`LADYBYTE_BUILD_LBX` in an Emscripten tree cannot produce a host compiler.

## Build the example

Use CMake 4+, Ninja, Python 3.11+, a native C++23 compiler, LBX 0.1.0
(tested at `aef3184`) and [emsdk](https://emscripten.org/docs/getting_started/downloads.html).
These Windows PowerShell commands start at the Ladybyte checkout with LBX
and emsdk alongside it. Use a fresh shell for native builds.

```powershell
cmake -S ../lbx -B build/web-host -DBUILD_TESTING=OFF
cmake --build build/web-host --config Release --target lbxc
$env:LBX_HOST_COMPILER = (Resolve-Path build/web-host/Release/lbxc.exe).Path
../emsdk/emsdk.bat install 4.0.23
../emsdk/emsdk.bat activate 4.0.23
$env:EMSDK = (Resolve-Path ../emsdk).Path
$env:EM_CONFIG = "$env:EMSDK/.emscripten"
$env:PATH = "$env:EMSDK/upstream/emscripten;$env:PATH"
python tools/ladybyte build --web --manifest examples/web/ladybyte.toml
python tools/ladybyte run --web --manifest examples/web/ladybyte.toml
```

Open [the local app](http://127.0.0.1:8000/) and stop the server with Ctrl+C.
Use `--config Release` on both commands for an optimized build.
The CLI puts each bundle under `examples/web/build/web/<config>/site`.

For a POSIX host with the SDK installed, activate it with
`source ../emsdk/emsdk_env.sh` and set `LBX_HOST_COMPILER` to the native
executable (usually `build/web-host/lbxc` with Ninja). Set
`LADYBYTE_LBX_SOURCE_DIR` if LBX lives elsewhere. Direct CMake equivalent
in an activated SDK shell:

```sh
emcmake cmake -S examples/web -B build/browser -G Ninja -DLADYBYTE_WEB=ON -DLBX_HOST_COMPILER="$LBX_HOST_COMPILER" -DCMAKE_BUILD_TYPE=Debug -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
cmake --build build/browser --target Counter
python -m http.server 8000 --bind 127.0.0.1 --directory build/browser/site
```

For Windows desktop, configure the [native prerequisites](./Projects.md)
and put the GVSbuild runtime bin directory on PATH. Use a separate build tree.

```powershell
cmake -S examples/web -B build/web-native
cmake --build build/web-native --config Debug --target Counter
build/web-native/Counter.exe --smoke
```

## Adapt an application

Use the example CMakeLists and manifest as a starting point. Add portable
sources to the executable before calling `ladybyte_configure_project`.
Set `application.entry` to the C++ entry point and `lbx.entry` to the LBX
translation unit. Put component headers under `paths.ui` and list local
include directories in `lbx.include_paths`. Include
`<ladybyte/ui/declarative.h>` from shared components. The host compiler
generates C++ for both targets. Use `__EMSCRIPTEN__` to isolate application
startup and any native-only includes. Older native-only projects need a separate Web entry branch.

In web main, call `ladybyte::ui::declarative::mount<MyComponent>()` or
`setContent(description)` and return. A component owns its captured state
until removal. Capture [State](api:ui::declarative::State) by value or use a retained component's
`this` pointer. Avoid references to render locals. Event writes coalesce
in a microtask. Call `update()` after writes outside bridge events.
Call `unmount()` outside rendering and callbacks. One module owns one root.
The default page exposes the module promise as `window.ladybyte`. For
another root, call `mountLadybyte(emptyContainer, statusParagraph)` and
keep the returned module separate. Global CSS shares the document.

| LBX | Browser behavior |
| --- | --- |
| Panel, Toolbar | Flex column and row, toolbar role; default gap 0 for Panel and 6 logical units for Toolbar |
| Label, Button | Span and non-submit button with plain text and native keyboard activation |
| CheckBox, RadioButton, Switch | Keyboard-activatable buttons with corresponding ARIA roles, checked state and sibling-local radio groups |
| ComboBox, Select | Native HTML single-choice pickers; shared items, selected index and committed SelectionChanged |
| TextInput, TextArea | Native browser input/textarea, committed UTF-8 string value, placeholder, bind:value, onChange and onSubmit |
| Slider | Range input with `range={ladybyte::ui::Range{0,100,1}}`, value, bind:value and onChange |
| ProgressBar | Progress normalized to the supplied range; explicit zero is empty; unknown mode is opt-in |
| SpinBox | Shared numeric range and committed decimal input, minus/plus buttons, ValueChanged |
| Separator | Passive horizontal or vertical rule with accessible separator role |
| Image | Shared public resource URI, alternative text and ImageFit; native also accepts a decoded resource |
| Component, custom factory, fragment, If, IfElse, ForEach | Transparent composition, mount-time constructor arguments, keyed sibling moves |
| Shared properties | id, class, css, box limits, margins, align, expand, visible, enabled, text and corresponding bindings on applicable controls |

The web builder adds `accessibleName` and `onInput`. A slider with
only onChange receives continuous changes. With both handlers, input is
continuous and change commits. Range events carry `ui::ValueChanged::value`.
Imperative and declarative range controls share the C++ numeric model:
finite increasing bounds, positive finite step, silent programmatic
clamping, and one-way numeric `bind:value` (write state explicitly in
`onChange` if desired). Both native and Web publish typed user changes
on mutation. Web uses an HTML range input for Slider and a normalized
HTML progress element for ProgressBar (value minus minimum), with the
value attribute set even at zero; it is absent only during explicitly requested indeterminate mode. SpinBox uses an HTML text field with
spinbutton semantics and button steppers; Separator uses a passive rule. The Web
range input snaps its visual/user value to HTML step constraints; native
pointer motion can be continuous and native keyboard steps use the same
configured increment. Programmatic C++ values remain clamped rather
than quantized.
Checkboxes, radio buttons and switches share native checked state and
the typed CheckedChanged event. `bind:checked` reads boolean State;
write back in onChange for two-way behavior. Setters, group changes and
radio peer exclusion are silent. Radio groups are local to direct
logical siblings, even when separate panels use the same group name.
Browser Tab/Enter/Space activation is supported; custom native focus
scopes and spatial radio navigation are not yet Web features. Use
`[aria-checked=true]` in browser-specific styles for the checked state.

ComboBox and Select use the same item list and selection model as native.
`bind:selectedIndex` reads `State<int>`; write the selected index in
`onChange` to update application state. -1 clears selection. Changing the
list preserves the index if it remains valid. Programmatic changes are
silent. Opening the HTML picker overlays other content and doesn't
change the surrounding layout. Picker appearance and keyboard preview
behavior follow the browser. The open-state query is best effort;
see [ComboBox](../ui/ComboBox.md).

Give buttons meaningful text and name range and progress controls. A key
is independent of id. Integer 1 and string "1" are the same native key.
Text controls use the same imperative text control model and typed event
dispatcher for imperative C++ and the LBX adapter. `bind:value` with
`State<std::string>` is two-way: committed user edits update the state;
programmatic state assignments update the input silently. Browser editing
uses native HTML controls, including IME, and counts graphemes with
`Intl.Segmenter` (not HTML's UTF-16 maxlength). Read-only and enabled
flags, validation, limit, placeholder and submission are supported.
TextArea supports wrapping, optional Tab insertion and newline on Enter;
Control/Meta-Enter submits, as does Enter when newline insertion is disabled.
The Web bridge rejects invalid UTF-8, embedded NULs and text exceeding 16 MiB;
textarea line endings follow browser LF normalization. Password masking/copy
protection is supported for single-line TextInput; Web TextArea cannot be
a password control and rejects password masking. Native and browser
Unicode segmentation and editing presentation may differ by implementation.

Unknown setters and native-only widgets fail C++ compilation. Use a
supported component in place of imperative OS-only UI. [Canvas](../ui/Canvas.md) shares the C++ graphics recorder and typed element references.

## Shared imperative UI

The Web LBX renderer retains the same Panel, Toolbar, Label, Button,
Image, text, range, toggle and dropdown widgets as the imperative API. Common properties and
DOM placement use one widget implementation and one event registry.
Button callbacks subscribe to the widget's typed Clicked event;
reconciliation updates callback captures without replacing keyed widgets.
The declarative reconciler owns its retained nodes, whereas imperative
Panel owns children inserted through its creation API. Do not mix the
two ownership modes in one root. [Image](../ui/Image.md) shares URI,
alt text and fit between both modes and renderers; native additionally
accepts decoded pixel resources. Browser assets must be included in
the public bundle.

The portable basic widget subset is also available without LBX, using
`<ladybyte/ui.h>` and the existing `ladybyte::ui` CMake target on both
backends. A view can accept its host's context and use the same C++ code:

```cpp
#include <ladybyte/ui.h>

ladybyte::core::EventConnection createCounter(ladybyte::ui::Context& context) {
    using namespace ladybyte::ui;
    auto& panel = context.createElement<Panel>(Orientation::Horizontal, 12);
    auto& label = panel.createElement<Label>("0");
    auto& button = panel.createElement<Button>("Add one");
    auto* labelPtr = &label;
    auto count = 0;
    return button.clicked.subscribe<Clicked>(
        [labelPtr, count](const Clicked&) mutable {
            labelPtr->setText(std::to_string(++count));
        });
}
```

The native host passes its window's Context. A Web host retains a
`ui::Context` and the returned connection for the Wasm module's UI lifetime.
Context owns one root; panels own children. Borrowed objects remain valid
until destroyed, not after replacement; lifetime guards and typed click
connections work on both targets. Remove or replace nodes after synchronous
event dispatch returns. A Web module can mount one imperative or declarative
root at a time; it rejects a second active Context. Host startup differs,
but the view code above is shared.

The current imperative subset is Element, Panel, Toolbar, Label, Button,
Image, Canvas, CheckBox, RadioButton, Switch, ComboBox, Select, TextInput, TextArea,
Slider, SpinBox, Separator and ProgressBar, with
ID/text/classes, CSS declarations, box constraints, visibility, enabled
state, panel orientation/nonnegative spacing, child insertion/removal/reorder,
and Button::clicked, plus the text and numeric range properties and events described above. DOM modifications are synchronous. Canvas records native C++ drawing commands and projects them through browser Canvas2D, including primary pointer and keyboard input. Other raw routed input, full native focus/scroll policy and custom overlay drawing remain backend-specific. Native-specific
headers and methods remain available in native builds; no claim of complete
UI parity is made. Declarative Web reconciliation uses actual imperative widgets for all sixteen supported concrete controls. Desktop and Android share the native SDL widget implementation. Web and UIKit now share the retained portable implementation; the UIKit projection supports Element, Panel, Toolbar, Label, Button, Image, CheckBox, RadioButton, Switch, TextInput, TextArea, Slider, ProgressBar, SpinBox, Separator, ComboBox and Select. This covers the Web widget set at the source API level; UIKit supports a basic CSS subset; advanced CSS, actual Xcode compilation and device validation remain pending. See [Projects](./Projects.md) for platform build details.

## CSS and resources

Use lowercase widget types in [shared styles](../ui/Styles.md).
Browser sheets can use Grid, Flexbox, custom properties, media queries,
transitions and animations. The example uses a root class for theme changes
and a reduced-motion query. Web layout uses border-box and browser defaults
for controls. Native theme metrics and native drawing are separate.

Set manifest global sheets in order. LBX `@style` registers a global sheet
on first use for the mount. `@style scoped` applies through the nearest
boundary, including the root and excluding nested component scopes.
Inherited properties and custom variables still cascade. Define keyframes,
registered properties and font faces globally. Inline CSS is for simple
declarations. Move complex syntax, strings and URLs to a sheet.

Use a single resource root and explicit public packages with app or builtin
mounts. Include and exclude patterns, prefix and strip_prefix select files.
All selected CSS, PNG, GIF, JPEG, WebP, TTF, OTF, WOFF and WOFF2 files are
public even if no widget currently references them. Keep secrets outside
public packages. Manual mounts and other schemes are skipped. Multiple roots,
package root overrides and mount collisions require restructuring.
Use unconditional imports and relative file names or absolute virtual URIs.
Use an absolute virtual URI for a parent directory. Traversal, remote URLs,
query strings, fragments, percent escapes, SVG, image-set and escaped URL
functions are unsupported. File names use ASCII letters, digits, dot,
underscore, tilde and hyphen, without a leading dot. Resource signatures
are checked before export. Only package trusted authored CSS and assets.
The browser validates declarations. The packager checks structural syntax,
references and supported at-rules.

## Deployment and verification

Serve the entire site directory over HTTP(S), including `app.wasm` with
MIME type `application/wasm`. Keep the shell CSP and same-origin assets.
Do not open index.html via file URLs. No server-side JavaScript, filesystem,
native event loop, worker, shared memory or Asyncify is needed.
Use a recent browser with CSS @scope, inert, Wasm exceptions and streaming
instantiation. Edge 159 on Windows was tested. Firefox, Safari and other
hosts require separate validation. Inspect Network, Elements and the
console for startup failures. Debug builds retain compiler debug info and
LBX line directives. Inspect generated files below `generated/lbx`.

```powershell
python tools/ladybyte check --web --manifest examples/web/ladybyte.toml
node modules/web/tests/browser.mjs "$env:LADYBYTE_TEST_BROWSER" examples/web/build/web/Debug/site
python modules/web/tests/integration.py --browser "$env:LADYBYTE_TEST_BROWSER" --font "$env:EMSDK/upstream/emscripten/test/freetype/LiberationSansBold.ttf"
```

Set `LADYBYTE_TEST_BROWSER` to a Chromium executable before configuring to
include browser tests in CTest. Node 22+ is required only for browser tests.
The isolated CLI test accepts an optional local test TTF and never installs
it. Without a browser it runs compiler and build checks only.
See the [backend decision](./WebArchitecture.md) for implementation details.

### Responsive images

[Picture and Source](../ui/Picture.md) use the shared viewport and density model and project a real HTML picture, source and img. Only exported bundle images are eligible; an unsuccessful decode advances to the next candidate.

The Web target reserves a 1 MiB WebAssembly stack for nested LBX builders by default. Override with `-DLADYBYTE_WEB_STACK_SIZE=<bytes>` when configuring CMake; Debug enables Emscripten stack-overflow checks. Heap growth does not grow this fixed stack.
