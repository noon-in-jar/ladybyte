# Semantic elements and HTML/CSS parity

Ladybyte has one UI tree for C++ and LBX, projected into native SDL
(Windows, macOS, Linux, Android), AppKit (macOS), UIKit (iOS), or real
browser elements. It does not embed an HTML renderer in native windows.
The standard vocabulary is based on the [MDN HTML element catalog](https://developer.mozilla.org/en-US/docs/Web/HTML/Reference/Elements)
and the [CSS reference](https://developer.mozilla.org/en-US/docs/Web/CSS/Reference).

## Document root

See [Document metadata](DocumentHead.md) for Head, Title, Meta, Link, Style and Base.

A native Context owns the logical document. Both `html` and `:root`
match its actual root, with the usual type and pseudo-class specificity.
A detached overlay is not a second document root. Existing `panel` and
other widget selectors continue to match their own types. The Web host
already has a real HTML document, with `html` and `body` provided by its
browser infrastructure. Browser `:root` selects `document.documentElement`.
The actual Ladybyte tree mounts into the host `#app` container below it.
The host reserves safe-area insets separately from authored content.

This first slice does not expose a separately authored Body/Html widget
or claim independent body-box parity on the native backends.

```css
html { color: #202734; }
:root { background-color: #EDEBDD; }
main { padding: 12px; gap: 8px; }
section { border: 1px solid #810100; }
span { color: #810100; }
```

## Implemented semantic containers

Include `<ladybyte/ui/semantic.h>` or `<ladybyte/ui.h>`. Every type below
is a distinct C++ Panel-derived container, so it has the same ownership,
layout, visibility, CSS and child movement contract as Panel. Its type
selector is its lowercase HTML tag. These selectors do not select legacy
Panel, Label or host elements accidentally.

| C++ / LBX factory | HTML tag |
| --- | --- |
| Div | div |
| Span | span |
| Address | address |
| Article | article |
| Aside | aside |
| Footer | footer |
| Header | header |
| Hgroup | hgroup |
| Main | main |
| Nav | nav |
| Section | section |
| Search | search |
| Figure | figure |
| Figcaption | figcaption |

```cpp
#include <ladybyte/ui.h>

void mount(ladybyte::ui::Context& context) {
  using namespace ladybyte::ui;
  auto& page = context.createElement<Main>();
  auto& section = page.createElement<Section>();
  section.setId("details");
  section.createElement<Label>("Ready");
  auto& inlineRow = section.createElement<Span>();
  inlineRow.createElement<Label>("Status");
}
```

The declarative C++ API accepts child descriptions or text (converted
to a Label child):

```cpp
#include <ladybyte/ui/declarative.h>

inline auto Page() {
  using namespace ladybyte::ui::declarative;
  return Main(
    Header("Dashboard"),
    Section(
      Span("Ready"),
      Button("Continue")
    ).id("details"),
    Footer("Ladybyte")
  );
}
```

With the matching LBX HTML/CSS parity compiler, these are built-in Ladybyte profile factories:

```cpp
inline auto Page() {
  using namespace ladybyte::ui::declarative;
  return <Main id="page" class="document">
    <Header>Dashboard</Header>
    <Section id="details" css="gap:8px">
      <Span>Ready</Span>
      <Button id="continue">Continue</Button>
    </Section>
    <Footer>Ladybyte</Footer>
  </Main>;
}
```

The updated Ladybyte profile lowers attributes to builder setters, including
`id`, `class`, `css`, `key`, `bind:visible` and `bind:enabled`.
Use `@style scoped` on a component; these built-ins do not introduce
extra scope boundaries. The standard LBX core profile remains unchanged;
qualify application components with their own namespace when names overlap.
Older LBX compilers treat the new tags as custom components, so use the
matching compiler branch when testing this feature.

On Web, the actual corresponding DOM tag is used, not a generic div for
every element. Native backends use the existing Panel layout and native
container views; semantic accessibility roles on native and true flowing
inline text are subsequent work. Span begins as a horizontal container
(inline-flex on Web); CSS line layout/wrapping and HTML content-model
validation are not part of this slice. All existing widgets remain
available under their original names and defaults. Use each backend's
documented [CSS subset](Styles.md) until more properties are implemented.

## Parity roadmap

Track element identity, children and attribute semantics, native projection,
Web projection, CSS, accessibility and platform verification separately.
An unavailable backend must be marked pending rather than claimed as
implemented. Existing controls can be reused rather than duplicated.

| Family | Scope / remaining work |
| --- | --- |
| Document | Explicit Html/Body model; remaining metadata extensions (initial Head, Title, Meta, Link, Style and Base are implemented) |
| Sections | h1–h6, appropriate default presentation, semantic accessibility and content validation |
| Text | p, blockquote, pre, hr, br, wbr, a, abbr, b, bdi, bdo, cite, code, data, dfn, em, i, kbd, mark, q, ruby, rp, rt, s, samp, small, strong, sub, sup, time, u, var, ins, del |
| Forms | form, fieldset, legend, label, input (all supported standard types), select, option, optgroup, datalist, textarea, button, output, meter, progress, selectedcontent (experimental capability tracked separately) |
| Lists | ul, ol, li, menu, dl, dt, dd; reusable virtualized native rows |
| Tables | table, caption, colgroup, col, thead, tbody, tfoot, tr, th, td |
| Interactive | details, summary, dialog; shared focus, keyboard, overlays; experimental geolocation control is permission-gated |
| Media | img, picture, source, map, area, audio, video, track |
| Graphics and embedded | canvas, svg, math; object, embed, iframe require an explicit resource and security model |
| Templates/runtime | template, slot, script, noscript are nonvisual or runtime/document constructs; portable application logic remains C++/WASM |
| Legacy | Obsolete HTML tags are recorded as deprecated, not new recommended widgets |

For CSS, work from [MDN's CSS property index](https://developer.mozilla.org/en-US/docs/Web/CSS/Reference/Properties)
and track longhands, shorthands, values, computed behavior and projection
per backend. Prioritize cascade/selectors, box model, flow, Flexbox/Grid,
typography, paint, overflow, positioning, adaptive layout, transitions
and keyframes. This is a roadmap, not a claim that the properties all
work today. Native widget styling defaults remain platform-appropriate
unless author CSS overrides them.
