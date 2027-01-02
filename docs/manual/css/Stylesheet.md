# CSS stylesheets

The `ladybyte::css` module was written using AI. It reads stylesheet text
in memory. Parsing has no effect on a window or widget. The module does
not resolve imports, match selectors, compute the cascade or render styles.

For applying supported declarations to widgets, see [UI styles](../ui/Styles.md).

## Parse a stylesheet

```cpp
#include <ladybyte/css.h>
#include <iostream>

int main() {
  using namespace ladybyte;
  auto sheet = css::parse("button { color: red !important; }");
  if (!sheet) {
    const auto& error = sheet.error();
    auto at = error.range.begin;
    std::cerr << at.line << ',' << at.column << ' ' << error.message;
    return 1;
  }
  const auto& rule = sheet->rules.at(0);
  const auto& property = rule.children.at(0);
  std::cout << rule.name << ' ' << property.name << ' ' << property.value;
}
```

[parse](api:css::parse) returns an owning [Stylesheet](api:css::Stylesheet)
or the first [Diagnostic](api:css::Diagnostic). Iterate the root rules and
each [Node](api:css::Node)'s children in source order. Repeated properties
stay separate.

| Node kind | name | value | Other fields |
| --- | --- | --- | --- |
| StyleRule | Selector text | Empty | Children include declarations and nested rules |
| AtRule | Keyword without the leading @ | Prelude | hasBlock distinguishes an empty block from a statement |
| Declaration | Property name | Value without the priority marker | important records the priority |

The parser checks structural syntax, including balanced delimiters and
quoted strings. It keeps selectors and values as text, without checking
property grammars or browser validity. Nesting is limited to 128 rule blocks.

## Timing values

Call `css::parseTimingFunction(declaration)` to interpret a single declaration
value as an owned `animation::Easing`. The conversion returns a diagnostic
with the declaration range on failure. Structural parsing alone accepts
unknown values. UI [styles](../ui/Styles.md) use this conversion.

The supported subset of [CSS Easing Functions](https://www.w3.org/TR/css-easing-2/)
accepts ASCII case-insensitive keywords `linear`, `ease`, `ease-in`,
`ease-out`, `ease-in-out`, `step-start` and `step-end`. Functions take
literal comma-separated arguments.

- `cubic-bezier(x1, y1, x2, y2)` requires finite numbers and both x values
  in [0, 1]. Both y values can extend beyond that interval.
- `steps(n[, position])` takes a positive integer fitting an int. Positions
  are `jump-start` (`start`), `jump-end` (`end`, default), `jump-both`
  and `jump-none` (requires at least two steps). The step keywords select
  one step at the corresponding end.

Piecewise `linear()`, escaped function names, expressions and lists are deferred.

## Feature-query grammar

The shared `css::matchesSupportsCondition(condition, environment)`
evaluates the condition grammar of
[CSS Conditional Rules Level 3](https://www.w3.org/TR/css-conditional-3/)
and the [Level 4 selector extension](https://www.w3.org/TR/css-conditional-4/).
Supply declaration and selector capability predicates for the installed
style engine. The callbacks receive the complete specified declaration
value (not a resolved or computed value) or one complex selector.

For example, the following is a small **grammar-only capability fixture**:

```cpp
css::SupportsEnvironment fixture{
  [](std::string_view property, std::string_view value) {
    return property == "color" && value == "red";
  },
  [](std::string_view selector) { return selector == ".card"; }
};
bool matches = css::matchesSupportsCondition(
  "(color: red) and selector(.card)", fixture);
```

Standard property names are decoded and case-folded; custom property names
retain case. Declaration priority is ignored and the value is preserved
for validation by the caller. Parenthesized and nested conditions support
`not`, `and` and `or`; ungrouped mixtures of `and` and `or` are invalid.
Unknown general-enclosed operands evaluate to false. Malformed delimiters,
unterminated input and excessive token/nesting sizes are rejected, matching
Ladybyte's strict stylesheet parser rather than CSSOM EOF recovery.
Unimplemented feature functions do not match. A feature query must not load
resources or depend on an element's computed variable values.

The UI module now supplies internal capability predicates using its actual
native value parsers: the portable AppKit/UIKit basic style grammar and the
SDL extensions (for example overflow, scrollbar width and supported image
URLs). A valid unresolved substitution tests the specified grammar rather than
the current variable values, and the query never loads resources. The single
family-name font contract does not claim support for full CSS fallback lists.
Selector tests require all nested arms to be supported, even in otherwise
forgiving `:is()` and `:where()` lists, and check explicit pseudo-element hosts.
Normal style matching retains its forgiving behavior.

The native stylesheet engines now compile a static feature selection from
the source, using the real capability predicates. This selection is reused
during viewport changes. Conditional traversal includes only supported
feature groups and currently active media groups. Inactive feature groups
do not validate unsupported style/resource declarations, register custom
properties or establish layer precedence. Leaf ordinals remain stable for
packaged font metadata and the active cascade.

Package imports may combine an optional layer, feature query and media query
in that order:

```css
@import "wide.css" layer(theme) supports(color: red) (min-width: 700px);
@import "fallback.css" supports(not (display: grid));
```

A bare declaration in `supports(...)` is equivalent to a parenthesized
declaration. Native loaders skip nonmatching feature imports before opening
the child, even if its file does not exist. Matching imports retain each
declaration's URI, and the layer, registered properties and font candidates
are active only when both conditions match. A feature-test URL is syntax only,
not an image request. The Web packager prepares declared local sheets at
build time and wraps the imported rules in browser feature and media
conditions; the browser evaluates the query and applies only matching rules.
Actual resource references within the child still follow package validation.
Resource-free runtime Head and component `<Style>` groups also accept
`@supports` with nested media and ordinary selectors. Head may declare
conditional global layers and registered properties; component scopes may
not. Resource functions, escapes and imports remain prohibited in runtime
styles even inside false groups or query preludes. Native runtime selector
queries use the native capability predicates. Packaged Web styles and conditional imports project supported Ladybyte
widget and inline selectors before the browser tests them. Unknown widget
types, unsupported pseudo-elements and invalid nested arms (even within
`:is()` or `:where()`) test false; ordinary selector matching is unchanged.
For example, `@supports selector(Panel > Label)` tests the projected
selector, and `@supports not selector(Panel:is(Label, MissingWidget))`
selects the fallback. The query accepts one complex selector, not a
comma-separated top-level list. Body's transparent host can introduce
several projected alternatives; all of them must be supported. Declaration
values and unknown feature functions are left intact. Browser runtime
Head/component feature groups apply the same authored selector vocabulary
before CSSOM parsing, so unsupported forgiving-list arms cannot be silently
dropped. Runtime feature conditions can select ordinary nested/scoped styles
and Head global registrations/layers. False groups are skipped after the
resource-free validation of the entire runtime stylesheet; they cannot
register properties or establish layer order. Runtime escapes, resource
functions and imports remain prohibited, even in false groups. The browser
continues to evaluate the projected feature condition using its actual
selector syntax support.

## Native reduced-motion media preference

The `prefers-reduced-motion` media feature evaluates the actual host
accessibility preference independently of the app's selected theme:

```css
Label.notice { padding: 6px; }
@media (prefers-reduced-motion: no-preference) {
  Label.notice { padding: 12px; }
}
@media (prefers-reduced-motion: reduce) {
  Label.notice { padding: 8px; }
}
```

UIKit reads the [system Reduce Motion setting](https://developer.apple.com/documentation/uikit/uiaccessibility/isreducemotionenabled?language=objc)
and observes the [status-change notification](https://developer.apple.com/documentation/uikit/uiaccessibility/reducemotionstatusdidchangenotification).
AppKit reads [NSWorkspace's accessibility preference](https://developer.apple.com/documentation/appkit/nsworkspace/accessibilitydisplayshouldreducemotion?language=objc)
and observes the workspace's accessibility-display change notification.
These notifications refresh retained styles without resizing the viewport;
the Apple portable cascade is tested, while physical native execution
remains to be verified.

SDL exposes a host-only `Context::setHostReducedMotion(std::optional<bool>)`
snapshot. The application/window host samples a real OS preference:

- Windows: [client-area animations](https://learn.microsoft.com/en-gb/windows/win32/winauto/client-area-animation)
  via `SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION)`.
- macOS and iOS SDL fallback: the same OS accessibility APIs used by the
  AppKit and UIKit hosts respectively.
- Android: [global animator duration scale](https://developer.android.com/reference/android/provider/Settings.Global#ANIMATOR_DURATION_SCALE)
  through the existing SDL JNI connection; zero requests reduced motion.
  A successful settings read uses Android's documented default of 1.0
  when the value is absent; a failed connection/read remains unknown.
  This matches [Chromium's Android preference interpretation](https://chromium.googlesource.com/chromium/src/+/82b75d34183c4a3a152b8e0232589b2242153703/ui/accessibility/android/java/src/org/chromium/ui/accessibility/AccessibilityState.java),
  rather than deriving the preference from a temporary animation state.
- Linux: the optional [XDG Settings portal](https://flatpak.github.io/xdg-desktop-portal/docs/doc-org.freedesktop.portal.Settings.html)
  `org.freedesktop.appearance/reduced-motion` setting. It uses an already
  installed GIO runtime if available. A cancellable worker performs bounded
  portal calls off the UI thread, including the legacy `Read` fallback.
  Without a readable supported portal/session the preference is unknown.

One sample is shared by all SDL windows per second, and each presented
window receives the cached snapshot before layout. Linux receives the
last completed asynchronous portal result (which may initially be absent).
An absent value means unknown, not no-preference: neither explicit
keyword matches it, nor does a bare negation. An unchanged snapshot
does not request another layout. A changed snapshot recomputes active
layers, typed defaults, font candidates, ordinary, generated and rich
styles. Web uses its actual browser media preference. The shared SDL
sampling/cascade, headless unknown case, and Linux decoder using genuine
GVariant objects are tested. The live desktop portal and physical
Windows/Apple/Android OS changes still require runtime verification.
This stage supplies CSS condition and cascade behavior, not an automatic
global animation-disable policy.

## Pointer and hover media conditions

[Interaction media features](https://www.w3.org/TR/mediaqueries-4/#mf-interaction)
can distinguish the primary interaction mechanism from all available pointing
devices. A touch-first device may also have an accurate mouse attached:

```css
@media (pointer: coarse) { Button { padding: 12px; } }
@media (any-pointer: coarse) and (any-pointer: fine) {
  Label.input-hint { color: green; }
}
@media (hover: hover) { Button:hover { color: blue; } }
```

`pointer` tests the primary device's precision (`none`, `coarse`, or
`fine`); `hover` tests the primary device's convenient hovering ability.
`any-pointer` describes the union, so coarse and fine can both match.
`any-hover` is true if at least one device can conveniently hover, and
`none` only when none can. Neither query detects keyboards or gamepads
that do not act as pointers. Boolean forms test for a non-none capability.

Native hosts can supply a typed `css::MediaInputCapabilities` snapshot via
the SDL host-only `Context::setHostInputCapabilities` method or the shared
Apple StyleTree lookup. Facts are optional independently; missing data is
not the same as a confirmed absent capability. Positive evidence from a
known primary device contributes to the union, but knowing a mouse exists
does not by itself identify the primary device. A known empty pointer set
implies no primary pointer or hover. Unknown conditions stay nonmatching
under a lone negation. Discrete interaction features do not accept ranges
or min/max prefixes.

A changed snapshot recascades ordinary styles, rich runs, generated
content, active layers, registered values and font selection without
requiring a viewport resize; an equal snapshot does not request another
layout. SDL windows share one main-thread capability sample per second;
newly shown windows receive the latest snapshot. The primary policy does
not change with the last input event. On Linux Wayland, SDL's actual
seat pointer and direct touchscreen capabilities provide the cursor-first
primary policy and affirmative union facts. X11 SDL may report a virtual
master pointer, so its direct touchscreen registrations contribute positive
coarse evidence without assuming a real mouse. When the X11 backend has
negotiated XInput2, an optional local checked XCB query uses SDL's existing
display connection to identify an enabled, attached slave pointer with
relative X/Y and button classes and the Xorg input-driver
[Device Node property](https://cgit.freedesktop.org/xorg/driver/xf86-input-libinput/tree/man/libinput.man?id=c674db53d9f092b0227d24aed58ef5f37ad53a71).
Only property names are queried; no node path or device file is read.
A direct-touch, master, floating, disabled or unbacked synthetic pointer
does not qualify. This supplies positive fine/hover evidence for supported
local Xorg devices, not a guarantee of every X11/XWayland, remote or pen
profile. Missing runtime libraries, unrecognized classes, hotplug errors
and incomplete inventories leave facts unknown. No XInput2 development
headers, extra mandatory dependencies, or event routing changes are
needed. Simulated touch/mouse/pen IDs and indirect touchpad gestures are not counted as
direct touchscreen evidence. Pen precision/hover, missing evidence and
unsupported video drivers (including dummy/offscreen) remain unknown;
absence from an incomplete device inventory is not proof of no input.
On Windows, the host uses [Raw Input device enumeration](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getrawinputdevicelist)
and the [pointer digitizer inventory](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getpointerdevices)
when available, with ready digitizer flags as a fallback. Mouse-port
presence alone is not proof of a cursor; remote sessions and unclassified
pen input preserve unknown facts. A local touchscreen with no detected
Raw Input mouse uses a touch-first primary policy; a detected cursor uses
fine-first. No changes to native input routing are required.
Android enumerates [enabled, nonvirtual InputDevice sources](https://developer.android.com/reference/android/view/InputDevice)
and chooses touch first when direct touch is present, otherwise a known
mouse/trackpad. Combined source masks are interpreted explicitly; a pen
or drawing tablet does not automatically imply a fine or hovering pointer.
An enumeration race keeps observed positives without inferring absent
devices. The native classifier tests cover mixed input, hotplug,
keyboard-only and unknown observations. The XInput2 reply parser and
actual XCB library ABI/accessors were verified with generated system headers. Physical Linux, Windows and
Android device testing and Windows/Android SDK builds remain pending;
the Android JNI bridge passed a host syntax check against real OpenJDK
JNI headers, not an Android NDK/device build.

UIKit phone/pad interfaces use a touch-first primary policy, independent
of display size or last-used device. Connected mice reported by
[GameController GCMouse](https://developer.apple.com/documentation/gamecontroller/gcmouse)
supply positive fine/hover union evidence; no connected mouse does not
prove that a pen or other fine/hovering device is absent. UIKit holds one
coherent cached snapshot and refreshes it on mouse connection/disconnection
and app/scene activation; a changed snapshot recascades without a resize.
SDL iOS shares the same policy with its one-second native sampling and
respects the host's existing indirect-input opt-in. An iOS app running on
a Mac, Catalyst, or an unrecognized interface idiom remains unclassified
rather than inventing touch based on a phone/pad layout. The portable
classifier and live cascade are tested; real iOS SDK/device builds remain
pending.

On macOS, AppKit and SDL read selected [IOKit registry usage-pair metadata](https://developer.apple.com/documentation/iokit/kiohiddeviceusagepairskey)
for registered HID devices with recognized physical transports. Complete
mouse or indirect touchpad application collections provide positive fine
and hover evidence; a real direct touchscreen supplies positive coarse
union evidence, not proof that a cursor is absent. Pen/direct-touch mouse
aliases, incomplete usage pairs and [GameController synthetic HID devices](https://developer.apple.com/documentation/gamecontroller/kiohidgcsyntheticdevicekey)
do not establish a fine pointer. Apple documents
[Mac touch-to-mouse emulation](https://developer.apple.com/documentation/technotes/tn3216-supporting-touch-input-for-games-on-macos?changes=__3),
so Ladybyte does not treat the macOS GCMouse inventory as physical hardware
or change native touch routing just to classify CSS. No HID device is
opened, no input reports or identities are read, and no input-monitoring
permission is requested. AppKit observes IOKit device appearance/removal
and app activation/display changes to refresh its coherent snapshot; SDL
macOS uses the shared main-thread sample. Unknown transports, unavailable
metadata, Sidecar/remote/pen capabilities and absent evidence stay unknown.
Portable classifier and same-viewport live cascade tests pass; actual Mac
SDK and hardware runtime remain unverified.

Web evaluates
the browser's actual interaction media features. The Chromium reference
test also uses the browser's touch-emulation capability to switch from a
no-pointer profile to a coarse-pointer profile and back at a fixed
viewport, verifying live packaged styles, registered values, rich and
generated boxes, and Head/component scope rules against the native media
evaluator. This is browser emulation, not physical OS device testing.

## Output color-depth media conditions

[Media Queries Level 5](https://www.w3.org/TR/mediaqueries-5/#color)
defines three independent integer range features for the output device:

- [`color`](https://developer.mozilla.org/en-US/docs/Web/CSS/Reference/At-rules/@media/color):
  the minimum bit count among color components, including the lookup
  table's components for indexed color; zero for a confirmed non-color output.
- [`monochrome`](https://developer.mozilla.org/en-US/docs/Web/CSS/Reference/At-rules/@media/monochrome):
  bits per pixel of a monochrome frame buffer; zero on a known non-monochrome output.
- [`color-index`](https://developer.mozilla.org/en-US/docs/Web/CSS/Reference/At-rules/@media/color-index):
  number of color lookup entries; zero if the output has no such table.

```css
@media (color >= 8) { Panel { border-width: 1px; } }
@media (monochrome > 0) { Label { color: black; } }
@media (min-color-index: 256) { Panel { background-color: white; } }
```

All support boolean, exact, min/max and comparison/range syntax.
A valid negative operand compares against the nonnegative output fact;
a fractional or exponent literal is not an integer. Number-valued CSS
math rounds to the nearest integer with ties toward positive infinity,
using the signed 32-bit CSS integer range. The existing math engine
handles infinities and NaN at the calculation boundary.

The renderer receives independent optional facts through
`css::MediaOutputCapabilities`, `Context::setHostOutputCapabilities` or
the Apple portable StyleTree output lookup. Zero is reported absence,
whereas unknown remains unknown even under simple negation. A changed
snapshot recascades ordinary/rich styles, generated content, layers,
registered properties and font aliases without changing the viewport.
Unchanged values do not request another layout. The typed evaluator
and native/portable cascade are implemented. Windows SDL now supplies
per-window output facts, as do AppKit and SDL Cocoa on macOS.
The other audited native hosts leave unsupported output facts unknown.
Do not equate the renderer's own texture format, CSS color calculation
precision, app theme or display scale with physical output depth. Web uses
actual browser media queries.

### Windows desktop output acquisition

For actual SDL Windows windows, the native HWND selects the largest
intersecting desktop monitor via
[MonitorFromWindow](https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-monitorfromwindow)
without substituting the primary monitor when none intersects. Each
window retains its own one-second sample; a monitor identity change or
window display-change/show/restore notification immediately refreshes
it. A missing output clears the facts. Equality avoids extra layout
and paint work, and two windows on different displays do not share
a global palette-depth snapshot.

The optional system DXGI 1.6 interface
[IDXGIOutput6::GetDesc1](https://learn.microsoft.com/windows/win32/api/dxgi1_6/nf-dxgi1_6-idxgioutput6-getdesc1)
exposes [BitsPerColor](https://learn.microsoft.com/windows/win32/api/dxgi1_6/ns-dxgi1_6-dxgi_output_desc1)
for the current display wire format. Match the exact attached monitor,
accept its documented SDR/advanced-color RGB spaces, reject conflicting
or stale output descriptions and use a current factory. This reports the
OS's exposed wire precision, not a guarantee of the panel's internal
precision, HDR reproduction or swap-chain format. Old SDKs or missing
interfaces leave the wire depth unknown.

A [monitor-specific GDI device context](https://learn.microsoft.com/windows/win32/gdi/hmonitor-and-the-device-context)
provides the [RASTERCAPS/RC_PALETTE and SIZEPALETTE facts](https://learn.microsoft.com/windows/win32/api/wingdi/nf-wingdi-getdevicecaps).
A confirmed non-palette device reports color-index zero; confirmed
palette use with a positive entry count reports that count. For a known
color wire output, monochrome is zero. Report color depth from the wire
only when the device is confirmed non-indexed, because indexed output
requires the lookup table's component precision, which is not supplied
by these APIs. No total GDI bits-per-pixel, renderer texture, gamma LUT
or guessed bit depths are interpreted as output component depth. The
provider uses only Windows system libraries, and dummy/offscreen hosts
remain unknown. Portable mapping and per-window sampling tests are
covered; actual Windows SDK compilation and hardware runtime validation
remain pending.

### macOS desktop output acquisition

AppKit and SDL Cocoa both read the current [NSScreen depth](https://developer.apple.com/documentation/appkit/nsscreen/depth)
of the actual window's screen. Apple's depth functions report component
sample precision and a color-space name. Known direct RGB and gray
formats are classified separately; padding/alpha bits do not increase
the color precision. Unknown, planar or inconsistent formats remain
unknown; no indexed table count is guessed from the pixel depth.
AppKit reacts to screen and backing-property changes, including display
configuration changes; SDL uses per-window sampling. This is the OS
screen format, not a measurement of physical panel or HDMI wire depth.
Native Mac SDK/hardware validation remains pending.

### Linux, Android and iOS: output-depth source audit

On these hosts no portable, unprivileged API audited here establishes
all or part of the active output's color-component depth, monochrome
depth or palette-entry count reliably:

- Linux X11 [visual types](https://www.x.org/releases/current/doc/xproto/x11protocol.pdf)
  describe X screen/window pixel representations and colormaps, not the
  active scanout of the particular monitor in a modern compositor.
  Wayland [output and buffer protocols](https://wayland.freedesktop.org/docs/html/apa.html)
  expose mode dimensions, refresh and client buffer formats; a buffer
  format is not the connected monitor's active component depth.
  DRM/KMS [max bpc](https://docs.kernel.org/gpu/drm-kms.html) limits
  connector depth and EDID describes capabilities, not necessarily the
  current negotiated precision. Do not read privileged/debugfs driver
  state or infer a monitor from an arbitrary connector.
- Android's [Display.getPixelFormat implementation](https://android.googlesource.com/platform/frameworks/base/+/refs/tags/android-15.0.0_r5/core/java/android/view/Display.java)
  returns a fixed RGBA_8888 value. Display mode, WCG/HDR support,
  native-window or EGL buffer configuration do not give active
  component depth or palette size. Use the actual window-associated
  Display for future independent gamut/refresh-rate queries.
- iOS [UIScreen](https://developer.apple.com/documentation/uikit/uiscreen)
  and [display traits](https://developer.apple.com/documentation/uikit/uitraitcollection/displaygamut)
  expose resolution, scale and gamut, but not current depth or palette
  capacity. A UIKit/CoreGraphics/Metal pixel format is not evidence of
  the screen's component precision; avoid a main-screen fallback.

The SDL host clears the three facts on unsupported/headless video
drivers; UIKit leaves its depth and palette facts absent. Web uses browser media
queries. Unknown facts do not match either positive or negated conditions,
and are distinct from confirmed zero. Use a base stylesheet declaration
as the fallback, not `@media not (color)` as an unknown-depth fallback.
The native source audit is complete; the missing public providers and
physical platform verification are tracked as limitations, not claimed
implemented. Gamut and dynamic-range information is a separate stage.

## Color gamut and dynamic range media conditions

[Media Queries Level 5](https://www.w3.org/TR/mediaqueries-5/#color-gamut)
defines discrete cumulative capability tests, not equality with an
exclusive display profile. A supported Rec.2020 gamut also matches P3
and sRGB; a confirmed below-sRGB device matches none. High dynamic
range also matches standard range, which matches visual devices.

```css
Panel { background-color: #7463a0; }
@media (color-gamut: p3) {
  Panel { background-color: color(display-p3 .48 .32 .72); }
}
@media (dynamic-range: high) { Label { color: white; } }
```

The native evaluator intersects independently supplied renderer and
output capability snapshots (`MediaColorCapabilities`). True requires
evidence for both; a known false on either side prevents support. A
higher positive threshold implies lower ones; a lower negative
threshold rules out higher ones. Undetermined or contradictory
evidence is not treated as absence, including under negation. Boolean
conditions test the lowest threshold. Range syntax and unknown
keywords are invalid for these discrete features. Host or renderer
updates trigger the shared ordinary/rich/pseudo, registered-property,
layer and font-selection cascade without viewport resizing.

The current native authored CSS renderer supplies an independent sRGB,
standard-range ceiling. In the SDL host, Cairo renders into RGB24 and
uploads XRGB8888 through the window surface. AppKit projects the same
mapped byte sRGB channels using native sRGB colors; UIKit uses the
standard component range of its native extended-sRGB color constructor
([Apple documentation](https://developer.apple.com/documentation/uikit/uicolor/colorwithred%3Agreen%3Ablue%3Aalpha%3A)).
OS-owned native control colors and video playback are not used to
infer authored CSS presentation capability. Even with a capable HDR
Rec.2020 screen, the current authored CSS renderer cannot match the
P3, Rec.2020 or high-range queries; their negations match when the
renderer limitation is known. A standalone layout context does not
claim a renderer. Missing actual display evidence can still leave
sRGB/standard range unknown, including on the headless SDL dummy
driver. AppKit and the SDL Cocoa host query the actual window's
[NSScreen gamut](https://developer.apple.com/documentation/appkit/nsscreen/canrepresent%28_%3A%29)
independently of its depth. UIKit and SDL UIKit read the actual window
scene's [screen](https://developer.apple.com/documentation/uikit/uiwindowscene)
and [display gamut](https://developer.apple.com/documentation/uikit/uitraitcollection/displaygamut),
not the app's overridden view traits or the primary display. A known visual
screen establishes standard range even when gamut is unspecified; P3 and
sRGB use the documented display capabilities. Neither screen API proves
Rec.2020 or HDR, and the authored renderer ceiling remains independent.
Screen configuration, backing properties, scene activation and viewport/trait
changes refresh the applicable snapshots. Physical Apple device testing
remains pending. Windows confirms visual output through the exact
[window monitor](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-monitorfromwindow)
without changing independent depth/palette observations. SDL X11 validates
actual window/display intersection; Wayland requires a native surface and
a matching compositor-fed SDL display-change event, because
[SDL_GetDisplayForWindow](https://wiki.libsdl.org/SDL3/SDL_GetDisplayForWindow)
can fall back to another display. Android uses the actual SDL native window
and the Activity's [WindowManager display](https://developer.android.com/reference/android/view/WindowManager#getDefaultDisplay())
with stable display id and validity, rather than a global primary display.
These visual providers establish standard range but not specific sRGB,
P3, Rec.2020 or HDR support. Unsupported, detached and headless outputs
remain unknown. Physical native platform validation is still pending.
Use unconditional base declarations for unknown capabilities. Web uses browser media
queries.
[Video-prefixed features](https://www.w3.org/TR/mediaqueries-5/#video-prefixed-features)
use the same discrete values as their graphics counterparts. A verified
shared presentation plane uses the graphics facts; a verified independent
video plane requires its own renderer and output evidence. The shared
evaluator and native/portable cascade support both through a separate
host snapshot. The current native framework does not yet implement a
video playback pipeline, so its video queries remain unknown, even under
negation; no video capability is inferred from graphics. Web delegates
queries to the browser, including the separate Web startup video. The
headless Chromium reference build reported both video-prefixed features
as unknown under all tested graphics profiles; the native evaluator also
passes controlled positive, negative, and conflicting video evidence. Native
provider integration remains deferred until a real media backend exists.

## Display-mode media conditions

[Media Queries Level 5](https://www.w3.org/TR/mediaqueries-5/#display-mode)
defines a discrete applied presentation mode: fullscreen, standalone,
minimal-ui, browser, or picture-in-picture. The evaluator also recognizes
the separate [Manifest Incubations](https://wicg.github.io/manifest-incubations/#display-mode-extensions)
extensions window-controls-overlay, tabbed and unframed; these do not
implement new native window features.

```css
@media (display-mode: fullscreen) { .toolbar { padding: 8px; } }
@media (display-mode: standalone) { .toolbar { padding: 16px; } }
```

The shared typed snapshot matches exactly one applied mode, independent
of viewport size. Boolean syntax is true for a known mode, while an
absent host observation remains unknown even under negation. Native
Context and the shared Apple style tree recascade registered properties
and generated content when the snapshot changes. Native host source
now maps visible Windows, Cocoa, X11 and Wayland SDL desktop application
windows to standalone or fullscreen using the applied SDL window flag.
The actual native window/surface (and Wayland toplevel) must exist.
Hidden or minimized windows may retain pending fullscreen requests, so
they are unclassified, as are external, popup and headless windows.
Maximized or borderless alone is not fullscreen. Host snapshots update
on presentation events and before rendering. Native AppKit uses the
actual bound window's [fullscreen style](https://developer.apple.com/documentation/appkit/nswindow/stylemask-swift.struct/fullscreen)
and [onscreen visibility](https://developer.apple.com/documentation/appkit/nswindow/isvisible),
not zoom or window geometry; hidden/minimized windows are unclassified.
Exact window notifications and fixed-viewport refresh cover fullscreen,
visibility and native view attachment changes. Native UIKit uses the
actual visible root-controller window in its own attached
[foreground scene](https://developer.apple.com/documentation/uikit/uiscene/activationstate-swift.property)
as standalone, including multitasking/windowed presentation. Background,
hidden and detached windows remain unknown. SDL UIKit uses the same scene
observation, but leaves fullscreen/borderless style requests unclassified:
status-bar styling is not proof of fullscreen. Android's generated
Activity observes its own started lifecycle and exact attached visible
decor/SDL view, aggregated visibility, and created/ready valid Surface
on the UI thread. It clears the snapshot before surface destruction,
detachment or Activity stop. A volatile generation/mode snapshot is
read through JNI; the render thread does not access Android View state.
This avoids relying on SDL's native window property alone, which can
outlive a destroyed surface. A confirmed live native shell is standalone;
actual [Activity PiP state](https://developer.android.com/develop/ui/views/picture-in-picture)
is recognized without adding a PiP-launch feature. A fullscreen or
borderless request alone is ambiguous and remains unknown. The
[Activity lifecycle](https://developer.android.com/guide/components/activities/activity-lifecycle)
and [SurfaceHolder callbacks](https://developer.android.com/reference/android/view/SurfaceHolder.Callback)
provide the lifecycle evidence. Actual Apple SDK, Android NDK/device
and physical native validation are pending.
A bare UI context does not assume any presentation mode. Web delegates to actual browser media
queries, not the requested manifest mode. Use unconditional base
declarations when the presentation is unknown.

## Display update media conditions

[Media Queries Level 5](https://www.w3.org/TR/mediaqueries-5/#update)
distinguishes a presentation whose rendered content cannot change
(`none`), one where changes are not smooth enough for animation (`slow`),
and an updating presentation without unusual speed constraints (`fast`).
The discrete values are exclusive. Boolean `(update)` is false for
`none` and true for `slow` or `fast`; a missing observation remains
unknown even under negation.

```css
@media (update: slow) { .indicator { transition-duration: 0s; } }
@media (update: none) { .interactive-hint { display: none; } }
```

The typed native Context and Apple style tree support live applied
capability snapshots; changing the capability recascades registered
properties and generated content independently of viewport or the
user's motion preference. The host must supply an actual capability
(including `none` for a verified static print output). The media type,
resolution, nominal display refresh rate and reduced-motion preference
alone are not an update-capability measurement. The native source audit
found no reliable automatic classification in the current hosts:

| Source | Actual evidence and limitation |
| --- | --- |
| SDL/Cairo | Cairo renders a mutable RGB24 image and [SDL_UpdateWindowSurface](https://wiki.libsdl.org/SDL3/SDL_UpdateWindowSurface) submits changed pixels; that is not a measurement of whether the output can display smooth animation. [SDL_DisplayMode](https://wiki.libsdl.org/SDL3/SDL_DisplayMode) reports nominal mode timing or unspecified zero. |
| Windows | [DEVMODE](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/ns-wingdi-devmodew) and [DXGI mode data](https://learn.microsoft.com/en-us/windows/win32/api/dxgi1_2/ns-dxgi1_2-dxgi_mode_desc1) describe refresh timing. SDL 3.2 Windows also approximates some fractional timing from DEVMODE. A mode timing is not panel response or end-to-end CSS presentation performance. |
| macOS / iOS | AppKit/UIKit invalidate native views for repaint; [NSScreen](https://developer.apple.com/documentation/appkit/nsscreen/maximumframespersecond) and [UIScreen](https://developer.apple.com/documentation/uikit/uiscreen/maximumframespersecond) report supported maximum frame rates. SDL Cocoa may fall back to nominal CVDisplayLink timing, and SDL UIKit uses the screen maximum. [CADisplayLink](https://developer.apple.com/documentation/quartzcore/cadisplaylink) coordinates frame callbacks, not measured visual response. |
| Android | [Display.Mode](https://developer.android.com/reference/android/view/Display.Mode#getRefreshRate()) reports mode refresh rate; SDL uses the Activity display's reported refresh rate. Neither that nor current mode identifies actual smooth content updates on e-ink or other unusual displays. |
| Linux | SDL XRandR derives nominal mode timings; [Wayland output mode](https://wayland.freedesktop.org/docs/html/apa.html#protocol-spec-wl_output-event-mode) reports millihertz, potentially zero for virtual output. [DRM/KMS](https://docs.kernel.org/gpu/drm-kms.html) mode timings likewise do not prove optical response or end-to-end presentation speed. |

There is no native static print presentation pipeline in the current
framework. Neither a successful frame submission nor a zero refresh
rate implies one of the three categories. Native automatic hosts therefore
leave the fact unknown. A verified host integration can set
`Context::setHostUpdateCapability` (SDL) or supply the internal Apple
style-tree lookup; it must clear the observation when evidence is lost.
The default styles remain usable in the unknown case. Web delegates to
browser media queries; Chromium screen and print emulation exercise
actual browser style changes.

## Custom media definitions (engine foundation)

[Media Queries Level 5](https://www.w3.org/TR/mediaqueries-5/#custom-mq)
defines named conditions such as:

```css
@custom-media --compact (width < 600px);
@custom-media --wide (width >= 1200px);
@media (--compact) or (--wide) {
  Panel { padding: 8px; }
}
```

The shared CSS library now parses custom media definitions and resolves
them through `css::CustomMediaRegistry`. Use `appendTopLevel(sheet)` in
source order, `resolve(environment)` for reusable resolved values, and
the three-argument `matchesMediaQuery` evaluator. Literal `true` and
`false`, empty media lists, forward references and last valid definition
wins are supported; names are case-sensitive, and cycles remain undefined.
Undefined names stay unknown even under negation. A defined list
evaluates to whether it matches, and aliases are logical boolean
features, not textual substitutions. Explicit registry limits protect
against unbounded aliases. Full document-wide stylesheet activation,
conditional import/runtime scope, and Web handling are separate pending
stages; the example is the intended authoring syntax, not yet a guarantee
for generated application stylesheets. The tested Chromium build ignores
the alias definition and the condition remains nonmatching; a separate
Web compatibility implementation is required.

## Reduced-data media conditions

[Media Queries Level 5](https://www.w3.org/TR/mediaqueries-5/#prefers-reduced-data)
defines a preference for content that requires less data:

```css
@media (prefers-reduced-data: reduce) {
  .download-heavy { display: none; }
}
```

The discrete values are `reduce` and `no-preference`; the boolean
query matches only `reduce`. Unknown matches neither value nor a lone
negation. Invalid values, min/max prefixes and range syntax do not match.
A host may pass a verified preference through
`Context::setHostReducedData(std::optional<bool>)` or the internal Apple
StyleTree lookup. Changes recompute the conditional cascade without
resizing; clearing the snapshot restores the unknown state. Native
automatic preference acquisition is tracked separately. A connection's
speed, metering or power state alone is not a verified preference for
data-saving content. The query itself does not cancel downloads or
change content loading policy. Web delegates to browser CSS and support
depends on the browser. Supply usable default styles for unknown hosts.

Android supports an optional data-saving preference observation, without
adding a manifest permission. If the host already has
`android.permission.ACCESS_NETWORK_STATE`, the generated Activity uses
the public [Data Saver API](https://developer.android.com/develop/connectivity/network-ops/data-saver).
The stock project template does not request that permission. A live
presentation is required; Android TV and unreadable/missing permission
remain unknown. `RESTRICT_BACKGROUND_STATUS_DISABLED` observes Data Saver
off; `WHITELISTED` confirms the device-wide restriction is active even
though this app is exempt. `ENABLED` can also mean a UID-only background
ban, as shown in the
[AOSP network policy implementation](https://android.googlesource.com/platform/frameworks/base/+/HEAD/services/core/java/com/android/server/net/NetworkPolicyManagerService.java),
so it remains unknown rather than pretending to establish device-wide
Data Saver. No network type, speed, metering or power inference. The
existing one-second native preference sampler re-reads the public
status with coherent Activity and presentation checks; clearing absent
or changing observations restores ordinary styles. No network request,
permission prompt, or setting change is performed. Actual Android
device testing and a supported source for the ambiguous status remain
pending.

On Apple platforms, the public
[Network path monitor](https://developer.apple.com/documentation/network/nw_path_monitor_t)
and [constrained path flag](https://developer.apple.com/documentation/network/nw_path_is_constrained%28_%3A%29?language=objc)
observe whether the current app's default network path uses an interface
in Low Data Mode (macOS 10.15+/iOS 13+). Only a satisfied path with that
observed flag produces a preference: constrained is reduce, unconstrained
is no-preference for that path. This is not a system-wide assertion about
every interface, a particular remote endpoint, or Internet reachability.
The unfiltered monitor neither opens connections nor requests network
permissions. Unsatisfied, waiting, unavailable, and inactive hosts stay
unknown, without guesses based on expense or network speed.

SDL Cocoa/UIKit read the shared observation during the existing render
loop; AppKit/UIKit native bridges refresh the actual cascade on path
changes without waiting for resize. Each monitor has its own atomic
snapshot; app suspension or host release invalidates it before cancellation,
and renewed activation starts a fresh monitor. Late callbacks cannot revive
the old snapshot or change a replacement host. Native bridge lookups
require the current visible window (and foreground-active scene on iOS).
The system Network framework is linked on Apple only. Portable lifecycle
and cascade tests are covered; actual Apple SDK compilation and device
verification remain pending.

### Windows and Linux data-saving evidence

The standard permits a user agent to choose a policy based on network
cost, but Ladybyte does not automatically equate metering with a
preference for reduced-data content. The public Windows
[ConnectionCost](https://learn.microsoft.com/en-us/uwp/api/windows.networking.connectivity.connectioncost)
and [INetworkCostManager](https://learn.microsoft.com/en-us/windows/win32/api/netlistmgr/nn-netlistmgr-inetworkcostmanager)
APIs describe cost, subscription limits, roaming and background policy,
not a separate foreground-content choice. Windows can mark a cellular
network as metered by default or automatically, rather than through a
user preference, as explained in
[Metered connections in Windows](https://support.microsoft.com/en-us/windows/experience/connectivity-networking/metered-connections-in-windows).

On Linux, [XDG NetworkMonitor](https://flatpak.github.io/xdg-desktop-portal/docs/doc-org.freedesktop.portal.NetworkMonitor.html)
and [GNetworkMonitor network-metered](https://docs.gtk.org/gio/property.NetworkMonitor.network-metered.html)
report default-connection cost/limitations. An unmetered result may
also mean the underlying information is unavailable.
[NetworkManager's metered state](https://networkmanager.dev/docs/api/1.52.0/nm-dbus-types.html)
may be configured, guessed from hardware/DHCP, or ambiguous with multiple
routes; it is not an independent preference for foreground content.
The documented [Settings portal](https://flatpak.github.io/xdg-desktop-portal/docs/doc-org.freedesktop.portal.Settings.html)
does not define a standardized reduced-data key.

Consequently Windows/Linux native windows leave the automatic condition
unknown rather than guessing either value. Hosts with independent verified
preference evidence may call `Context::setHostReducedData(true)` or
`false`; that snapshot survives resize and rendering on these hosts.
Clear it with `std::nullopt` when evidence is lost. No cost queries,
privileged settings reads, network probes or extra dependencies are
introduced. SDL software-window regression exercises the fallback and
both explicit values. Actual desktop device verification remains pending.

## Contrast and reduced-transparency media conditions

[Media Queries Level 5](https://www.w3.org/TR/mediaqueries-5/) includes
discrete accessibility preferences that can alter an authored style
without changing the viewport or application theme:

```css
@media (prefers-contrast: more) {
  Button { border-width: 2px; }
}
@media (prefers-reduced-transparency: reduce) {
  Panel { background-color: #ffffff; }
}
```

`prefers-contrast` accepts `no-preference`, `more`, `less` and `custom`;
`prefers-reduced-transparency` accepts `no-preference` and `reduce`.
Their boolean forms match a preference other than no-preference.
Ranges, min/max prefixes and unrecognized values do not match, including
under a lone negation. An unavailable host fact stays unknown rather
than being treated as no-preference; the two facts are independent.

Native hosts use a typed `css::MediaAccessibilityPreferences` snapshot
via `Context::setHostAccessibilityPreferences` or the Apple StyleTree
lookup. A changed snapshot invalidates ordinary and rich styles, generated
content, active layers, registered values and font selection at the same
viewport. An unchanged snapshot does not request another layout. The
FeatureLab contrast and transparency indicators remain neutral when
there is no host evidence. UIKit reads the public
[Increase Contrast](https://developer.apple.com/documentation/uikit/uiaccessibility/isdarkersystemcolorsenabled?language=objc)
and [Reduce Transparency](https://developer.apple.com/documentation/uikit/uiaccessibility/isreducetransparencyenabled?language=objc)
preferences and refreshes the coherent snapshot on their change notifications
and app/scene activation. AppKit reads NSWorkspace
[Increase Contrast](https://developer.apple.com/documentation/appkit/nsworkspace/accessibilitydisplayshouldincreasecontrast?language=objc)
and [Reduce Transparency](https://developer.apple.com/documentation/appkit/nsworkspace/accessibilitydisplayshouldreducetransparency?changes=_3&language=objc)
and refreshes on its accessibility display notification. SDL on Apple
uses the shared main-thread one-second sampling. An enabled Increase
Contrast preference is `more`, disabled is `no-preference`; Reduce
Transparency maps independently. No forced palette, custom or less
contrast is inferred from these settings. Portable mapping/cascade tests
pass; actual Apple SDK/device runtime remains pending.
On Windows, the public [SPI_GETHIGHCONTRAST](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-systemparametersinfow)
setting provides `more` or `no-preference` independently of the
optional Windows SDK C++/WinRT [UISettings.AdvancedEffectsEnabled](https://learn.microsoft.com/en-us/uwp/api/windows.ui.viewmanagement.uisettings.advancedeffectsenabled)
property (Windows 10 version 1703 and later), which reports whether
system transparency effects are enabled. Missing interfaces, failed
queries or SDKs without the projection leave the respective fact unknown.
On Android API 34+, [UiModeManager.getContrast()](https://developer.android.com/reference/android/app/UiModeManager#getContrast())
provides a finite value from -1 to 1: negative is `less`, positive is
`more`, zero is `no-preference`. API 28–33 remain supported with
unknown contrast. Linux shares the optional asynchronous
[XDG Settings portal](https://flatpak.github.io/xdg-desktop-portal/docs/doc-org.freedesktop.portal.Settings.html)
worker for reduced motion and contrast (`org.freedesktop.appearance`,
`contrast`: 1 higher, 0 or other documented enum values normal).
Missing/malformed portal values remain unknown; rendering never waits
for D-Bus. Linux and Android do not fabricate reduced transparency
when the public host setting is unavailable. Native classifier and
headless tests exercise these independent preferences; actual Windows,
Android and Linux desktop portal sessions require device verification.
Web evaluates the browser's real conditions. The Chromium test changes
all four contrast states and both transparency states at a fixed
viewport, comparing the actual browser media queries to the native
reference and checking packaged and resource-free Head/component styles.
## Forced colors media condition

[CSS Color Adjustment](https://www.w3.org/TR/css-color-adjust-1/) and
[Media Queries Level 5](https://www.w3.org/TR/mediaqueries-5/) define
`forced-colors: none | active`. A boolean `(forced-colors)` matches active;
unknown keywords and range syntax do not match. The native media evaluator
takes a separate renderer fact: `css::MediaForcedColors`. Its default is
inactive unless the renderer has a complete, actually enforced host
palette. The Windows SDL host now enables it from a stable contrast-theme
snapshot. Other native hosts remain inactive even when their independent
contrast preference increases. Never infer active from that preference alone.

When the renderer actually enforces a palette, an active mode uses
the palette's independently determined contrast classification
(`more`, `less`, or `custom` if unclassified), instead of the host's
ordinary preference. Native SDL activation is covered with controlled
host snapshots, while physical Windows validation is pending.
On Web, the browser already enforces its
palette and honors `forced-color-adjust: none`; real Chromium tests
exercise active/inactive media, palette colors and opt-out. DevTools
emulates features independently, so the test supplies a coherent active
forced-color and custom-contrast profile explicitly.
The native shared cascade now accepts the inherited
`forced-color-adjust: auto | none | preserve-parent-color` property.
It follows ordinary, rich-inline, variable, CSS-wide and layer
resolution; author colors are unchanged while forced colors are
inactive. The internal typed palette projection preserves semantic
system color roles, the original background alpha, author opt-outs
and inherited used text colors. Chromium comparison additionally checks inherited opt-out, explicit auto reset and preserve-parent-color. A palette must contain all opaque
system roles before it can be used, and clearly dark/light Canvas
colors are classified using CIE Lab lightness. Ordinary SDL fill and text paint now use that projection when a
complete palette is injected through a private renderer test boundary.
The native cascade retains the originating system role separately
from its resolved author color, including inherited ordinary
foregrounds, border sides and outline. Test injection deliberately
does not activate `forced-colors`; ordinary border side and outline paint now follows retained system roles,
currentColor, native button/field border roles and keyboard-focus colors
without adjusting border widths, offsets, radii or dash patterns. Native
toggle indicators, range/progress tracks, selected fills and pressed
stepper paint project local palette colors for legacy and token themes.
Live palette replacement and author opt-outs are exercised against
recorded drawing commands. SDL text selection uses paired Highlight
and HighlightText, clipping the selected glyph repaint to existing visual
selection rectangles without changing caret, shaping or IME underline.
ComboBox/Select and datalist popups use Field/FieldText, with highlighted
and disabled rows using Highlight/HighlightText and GrayText respectively.
Native menu tabs and popup rows use Canvas/CanvasText, Highlight/HighlightText,
GrayText and ButtonBorder; MenuBar still excludes author CSS but honors
inherited forced-color opt-out. Picker popups use Field/FieldText and
selected calendar days use Highlight/HighlightText. ColorPicker preserves
actual color swatch data. SDL rich inline text retains author-computed
foregrounds and semantic system roles separately from used ink, so nested
opt-outs restore authored colors, preserve-parent-color uses inherited
paint, and links and marked text use LinkText and Mark/MarkText. The
projected colors are retained in actual glyph runs, including their
backgrounds, and refreshed on palette replacement. Generated text/boxes,
list markers, placeholders and dialog backdrops retain explicitly resolved
system roles separately from author-computed channels. Generated
and backdrop inherited ink follows the host's used ink in preserve-parent-color
and its original author ink when opted out. Automatic placeholder ink uses
GrayText unless an explicit (including inherited) system-color role
applies. Auto backdrop adjustment preserves author alpha. The native forced canvas covers the entire
drawable (including transparent roots and safe areas) while respecting
root opt-out. Direct forced-color-adjust declarations are supported on
before/after, placeholder and backdrop; initial resets to auto, variables
and cascade layer rollback work, and marker inherits the originating
element's adjustment (Chromium ignores a directly authored marker value).
This follows the applicable pseudo-element subset in
[CSS Pseudo-Elements](https://www.w3.org/TR/css-pseudo-4/) and
[CSS Lists](https://www.w3.org/TR/css-lists-3/); actual Chromium is
tested with active and inactive mode. Existing SDL UI paint paths have
been audited, including native menu/picker/selection and scroll indicators;
images, literal color swatches and app-owned canvas drawing retain their
data colors. Custom selection pseudo-element styling is outside this
implemented declaration subset. Native Apple host activation and actual SDK/device rendering
validation remain pending. Apple portable StyleTree now exposes a separate ordinary
used-paint projection without modifying the author cascade. Private
palette tests preserve system roles, background alpha, inherited
opt-outs and the native default when color is unavailable, including
palette replacement and removal. Ordinary native buttons and fields now
establish their own semantic ink and surface independently of inherited
arbitrary author text colors. Explicit system colors remain intact,
including inherited system foregrounds; a LinkText foreground does not
replace a ButtonFace surface. Disabled native controls retain GrayText;
author background alpha, opt-outs and preserve-parent-color are retained.
The same shared semantic rules feed SDL and Apple portable paint, with
real Chromium control-role comparisons against its own system palette
(not fixed RGB values). The UIKit and AppKit bridges now retain the author style for layout
and a distinct used presentation snapshot for scene/surface paint,
ordinary text and uniform solid borders. The author border width and
corner geometry remain the layout contract; mixed-side/non-solid
borders and CSS outlines are still outside the Apple paint subset.
A complete injected palette enables a supplemental Highlight focus
cue for native keyboard focus, separate from authored CSS outlines.
The cue is non-interactive, is removed on opt-out or palette removal,
and does not replace native responder behavior. Portable Apple tests
exercise palette replacement, disabled state, hidden scene and
inactive paint equality. Actual Apple SDK/device validation and
remaining native control, interaction and rich/pseudo paint are pending.
Portable toggle and range paint now has a distinct optional control
palette: checked/mixed indicators and active range fill use Highlight,
disabled indicators GrayText, switch thumbs use paired HighlightText
when checked, and range tracks use ButtonBorder. Theme tokens and
authored text color are unchanged. UIKit source wiring covers the native
checkbox/radio symbol tint, switch on/thumb and inherited off-outline
tint, slider track/thumb, meter, determinate progress and indeterminate
activity color; palette removal restores existing native defaults. On
AppKit the public [slider track fill](https://developer.apple.com/documentation/appkit/nsslider/trackfillcolor)
in supported appearances, native button content tint and
[meter fill colors](https://developer.apple.com/documentation/appkit/nslevelindicator/fillcolor)
are used. AppKit switch and progress-indicator colors remain OS-owned;
unexposed channels (including native knob/track and glyph interiors)
are not claimed as enforced. No private API, custom-drawn replacement,
or global theme change is used. The Apple portable editor projection
independently evaluates the placeholder's direct adjustment: automatic
GrayText, explicit/inherited system roles, author opt-out, and
preserve-parent-color. A direct auto reset works even when the host
has opted out and the native author foreground is unknown. Author
values and the symbolic inheritance bit stay separate from the used
hint. Active editor decoration carries used caret ink and
Highlight/HighlightText selection roles. UIKit bridges set the native
editor's public inherited tint and restore it on removal; actual
selection fill and selected glyph colors remain OS-owned there.
AppKit's privately owned multiline NSTextView uses the public
[selected text attributes](https://developer.apple.com/documentation/appkit/nstextview/selectedtextattributes)
and [insertion point color](https://developer.apple.com/documentation/appkit/nstextview/insertionpointcolor),
retaining the original attributes and caret color. The shared
single-line field editor now borrows paint only for its confirmed
native owning field and current first responder. The per-editor lease
captures and restores only the three changed color channels; it
preserves other selection attributes and does not overwrite a channel
already reset by AppKit. End-editing callbacks block reentrant styling
until a new confirmed editing session, and secure-field replacement,
disable, opt-out and disconnect release the lease. A stale release
cannot modify another control's lease. Portable ownership tests cover
these transitions; actual AppKit editing-session rendering still
requires native SDK/device verification.
The Apple ComboBox, Select and TextInput suggestion popup use a
separate optional choice palette: Field/FieldText surface and row ink,
Highlight/HighlightText for the active selectable row, GrayText for
disabled rows/group headings, and ButtonBorder for existing UIKit
separators. The UIKit native table cell uses public background/content
configuration and accessory tint, returning to native configuration
when the palette is absent. AppKit native row views use public
[background and selection drawing hooks](https://developer.apple.com/documentation/appkit/nstablerowview)
with native table navigation, scroll and selection unchanged. Palette
updates repaint only existing/recycled rows, never reload option data
or allocate one view per item; suggestions receive the same palette
even when their picker is created later. The popup contract is covered
with large grouped data and palette replacement/removal. Native Apple
runtime, OS-owned popup chrome and remaining stepper/picker paint are
not claimed as verified.
No change is made to text storage, selection ranges, IME or responder
behavior by the palette projection. Physical Apple rendering remains pending.
The Windows host now has a contrast-theme palette acquisition provider.
It uses [SPI_GETHIGHCONTRAST](https://learn.microsoft.com/windows/win32/winauto/high-contrast-parameter)
and the documented [GetSysColor](https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-getsyscolor)
roles for window, button, disabled text, selection, and hyperlink colors.
It accepts a stable observation of the enabled mode and two identical
complete, opaque color sets; a missing preference or inconsistent sample
cannot supply a palette. Field and Canvas share the window pair;
active/visited links share the hyperlink ink, ButtonBorder uses button
ink, and Mark, SelectedItem and AccentColor use the selection pair.
These aliases reflect available contrast-theme colors, not independent
Windows settings. The actual Canvas/CanvasText contrast ratio classifies
the palette as more (at least 7:1), less (at most 2.5:1), or custom
(otherwise), consistent with [Chromium's Windows policy](https://chromium.googlesource.com/chromium/src/+/refs/tags/130.0.6723.39/ui/native_theme/native_theme_win.cc). Pure native tests
cover the mapping and torn samples. The SDL Windows video driver shares
one immutable sampled snapshot across visible windows, using the existing
one-second host sampling interval. A complete active snapshot drives both
used paint and the same ordinary/rich media environment, including
conditional registered properties, layers, fonts and generated content.
Clearly dark/light Canvas determines the preferred color scheme; for
intermediate lightness the ordinary host preference is used. Turning the
contrast theme off (or losing a coherent snapshot) restores the ordinary
palette and media. Private injected palettes remain independent and never
activate the media query. No activation is inferred for dummy/offscreen,
Apple, Linux or Android hosts. Physical Windows validation is pending.

### Host capability and feature queries

Forced colors are distinct from a high-contrast appearance or a normal
system theme. [Media Queries Level 5](https://www.w3.org/TR/mediaqueries-5/#forced-colors)
requires enforcement of a user-selected limited palette. The native
host audit therefore distinguishes the following:

- **Windows SDL:** real contrast-theme palette, active when the documented
  flag and coherent opaque colors are present. Physical Windows builds
  and runtime checks are still required.
- **macOS/iOS (AppKit, UIKit and SDL fallback):** the public
  [AppKit Increase Contrast](https://developer.apple.com/documentation/appkit/nsworkspace/accessibilitydisplayshouldincreasecontrast)
  and [UIKit Increase Contrast](https://developer.apple.com/documentation/uikit/uiaccessibility/isdarkersystemcolorsenabled)
  preferences request more contrast, and
  [dynamic semantic system colors](https://developer.apple.com/design/human-interface-guidelines/color/)
  adapt to appearances. These are not evidence of a user-limited forced
  palette. Keep native controls and their OS-owned presentation; expose
  `prefers-contrast` independently, never fabricate active forced colors.
- **Android SDL:** [UiModeManager.getContrast](https://developer.android.com/reference/android/app/UiModeManager#getContrast())
  reports a contrast level (API 34+); Android's
  [dynamic themes](https://developer.android.com/design/ui/mobile/guides/styles/themes)
  produce a general color scheme, not a forced limited user palette.
  Keep the contrast preference and do not activate forced colors.
- **Linux SDL:** the [XDG Settings portal](https://flatpak.github.io/xdg-desktop-portal/docs/doc-org.freedesktop.portal.Settings.html)
  exposes contrast, accent and appearance preferences, not a complete
  forced palette. [GNOME](https://developer.gnome.org/hig/guidelines/ui-styling.html)
  high-contrast styling and [KDE KColorScheme](https://api.kde.org/kcolorscheme.html)
  are toolkit-specific appearance APIs; a selected theme does not prove
  enforced limited-palette mode. Do not add toolkit dependencies or
  infer from theme names.
- **Web:** query the browser; no Ladybyte-side forced palette inference.

`@supports (forced-color-adjust: none)` now reports true for SDL's
implemented property regardless of the current host mode, including on
SDL hosts where no forced palette is available. CSS-wide values, valid
substitution syntax and the three supported keywords use the actual
declaration validator; unsupported values remain false. The same
capability is used by packaged imports, direct styles and runtime LBX
Head/scoped Style. Use `@media (forced-colors: active)` to detect actual
activation, not `@supports`. UIKit/AppKit's basic capability remains
conservatively false: the grammar and available native paint projection
are tested, but these backends do not expose a complete actual forced
palette and some native paint channels are OS-owned. Web delegates both
queries to the browser. Actual OS/device validation remains separate
from tested source-level capability.

## Tokens and source positions

[lex](api:css::lex) returns [tokens](api:css::Token) including whitespace,
block comments and a final End token. Keep the source alive and unchanged
while reading token text. Escapes retain their original spelling. Functions
and URLs use identifiers and separate punctuation tokens. This is a
structural subset of [CSS Syntax](https://www.w3.org/TR/css-syntax-3/).

A [SourceRange](api:css::SourceRange) includes its beginning and excludes
its end. [SourceLocation](api:css::SourceLocation) counts UTF-8 bytes from
offset zero. Lines and byte columns start at one. CRLF counts as one line
break. A tab occupies one byte column.

## Standard CSS nesting

Structural `parse` retains authored nesting. Call
`css::expandNesting(sheet)` to lower it into ordered style rules and
group blocks without changing the original tree:

```css
Panel.card, #highlight {
  color: navy;
  > Button { color: red; }
  &.active { padding: 8px; }
  color: green;
}
```

The nested button selector is `:is(Panel.card, #highlight) > Button`,
so the maximum parent specificity applies even when only the class arm
matches. Multiple parent references, implicit descendants, leading
combinators and explicit `&` inside selector functions are supported.
At top level, `&` matches `:scope` with zero specificity.
Declaration runs retain the exact parent selector list and source URI;
declarations after nested rules are emitted after them rather than
hoisted. Unlike an explicit `&` selector, these runs continue to match
parent pseudo-elements. Nested `@layer` blocks retain their grouping
and normal layer priority. Conditional group syntax can be lowered,
but evaluating those conditions on native hosts is a separate stage.
Nested `@scope` and name-defining at-rules inside a style rule are not
supported by this lowering stage. This is separate from Sass expansion;
`&Suffix` is not valid standard CSS concatenation.

Expansion is limited to 16 nested style/group levels, 65,536 bytes per
expanded selector, 100,000 emitted rules and an 8 MiB expansion budget.
The existing renderer selector/value subset and strict validation apply.
See [CSS Nesting Level 1](https://www.w3.org/TR/css-nesting-1/).

## Convert SCSS directly to the CSS tree

```cpp
auto result = ladybyte::css::parseScss(R"(
  $ink: navy;
  .toolbar {
    button { color: $ink; }
    &:hover { color: white; }
  }
)");
```

[parseScss](api:css::parseScss) produces two sibling rules,
`.toolbar button` and `.toolbar:hover`. The first declaration has the
value `navy`. Expanded nodes retain ranges in the original SCSS.
No intermediate CSS file or compiler is involved.

Use brace-based SCSS with simple semicolon-terminated variable assignments,
block-local shadowing, line comments, descendant nesting and a single
parent selector per selector. Keep variable values simple. Substitution
operates on unquoted references. Selector lists expand across parents.
Declarations following nested rules start a new rule to preserve order.
Expansion uses an 8 MiB cumulative budget for substitutions and selector text.

Full Sass evaluation is deferred. Indented Sass, interpolation, mixins,
module loading, control flow, arithmetic evaluation and at-rule bubbling
are outside this subset. Supported top-level directives are `@media`,
`@supports`, `@font-face`, `@keyframes`, `@layer` and `@charset`.
Unknown directives and undefined variables produce diagnostics. Other
unsupported expressions may remain literal text. Successful parsing does
not guarantee Sass compatibility.

## Compute custom properties

The syntax tree preserves custom declarations and their `!important` flag.
For native style engines, `css::CustomPropertyCascade` collects declarations
in cascade order and computes a `css::CustomProperties` environment from an
optional already-computed parent environment. `css::substituteVars` replaces
`var()` function tokens using that environment, including nested fallbacks;
it returns no value when substitution fails. An engaged empty string is a
valid custom value. Cycles are detected among the definitions on one element,
including dependencies in unused fallbacks. Strings and comments do not
introduce variable references. Expansion is bounded to 128 levels, 1 MiB per
value and 8 MiB of expansion per computation. This helper performs no I/O,
matching or ordinary-property grammar validation. See the
[UI manual](../ui/Styles.md#custom-properties-and-variables) for runtime
cascade behavior and [CSS Variables Level 1](https://www.w3.org/TR/css-variables-1/).

## URLs and imports

`css::parseUrl(declaration, value)` decodes a CSS URL function or quoted
import string, including escaped characters and hexadecimal escapes. It
returns the raw reference or a diagnostic. Top-level imports must come
before other rules, except leading layer order statements. Use the [asset adapter](../ui/ExternalStyles.md) to
resolve virtual URIs, load imports and attach rules. Relative URLs in
custom properties use the consuming declaration's base as described in
[CSS Variables](https://www.w3.org/TR/css-variables-1/). See also the
[CSS import rule](https://www.w3.org/TR/css-cascade-5/#at-import).
