# Semantic elements and HTML/CSS parity

API reference: [Element](api:ui::Element), [Panel](api:ui::Panel), and [declarative descriptions](api:ui::declarative::Description).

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

The logical Window and Body elements are described below; they do not create an additional operating-system window.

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
container views; semantic accessibility roles on native remain subsequent work. Outside a text block, Span is a horizontal container
(inline-flex on Web); Inside a rich text block, Span is an inline formatting node instead. General mixed-widget inline flow and HTML content-model validation remain separate work. All existing widgets remain
available under their original names and defaults. Use each backend's
documented [CSS subset](Styles.md) until more properties are implemented.

## Explicit document structure and text blocks

`Window` describes the existing native window's logical document root (it
does not allocate another platform window). It is optional; existing root
`Panel` or `Main` applications continue to work. A Window can contain one
`Body` and no other direct elements; the Body contains normal visual
widgets. `Head` remains a separate context-owned [metadata descriptor](DocumentHead.md).

```cpp
using namespace ladybyte::ui::declarative;
setContent(context, <Window class="application">
  <Body id="content">
    <H1>Welcome</H1>
    <P>Plain text with a binding or C++ expression.</P>
    <Pre text={"  line one\n  line two"}/>
    <Blockquote>Some quoted text.</Blockquote>
    <Br/>
    <Hr/>
    <Button>Continue</Button>
  </Body>
</Window>);
```

Imperative usage: `context.createElement<ui::Window>()`, then
`window.createElement<ui::Body>()`, then `body.createElement<ui::H1>("Title")`.
Both shared APIs retain widget identity and support existing CSS, IDs, classes,
visibility and text binding. These selectors are distinct:

```css
Window { background-color: white; }
:root { color: black; }
body { padding: 12px; }
h1 { font-size: 30px; }
blockquote { border-left: 1px solid gray; }
```

On Web, Window and Body project to the existing `html` and `body` elements;
they are not nested invalid document markup. Body's visual descendants remain
inside Ladybyte's safe-area host (`#app`), so browser-only direct-child
selectors targeting Body need to account for that host. Window removal restores
host attributes and never destroys the browser document. Native uses logical
panel containers; `:root` and `html` still refer to the current Context root
even when Window is omitted.

H1–H6, P, Pre, and Blockquote are retained text elements. Plain text comes
from a literal, `text`, or `bind:text`, with default heading sizes and
weight and monospaced Pre. SDL and Web have default Blockquote indentation;
the Apple native adapters can use explicit padding CSS. Use an explicit
string for whitespace/newlines in Pre; LBX markup text normalization is not
disabled. Native wraps/arranges text using its existing text layout engine and
the current stack, not HTML flow. Br is an empty line in native vertical
stacks, not a line-break engine for inline siblings; Hr is a horizontal
native separator. On Web each uses its real corresponding DOM tag. UIKit
uses header accessibility traits; full native heading levels and text selection remain future work. Supported nested phrasing markup uses a shared rich text tree (see below), not a stack of labels. Actual native Apple runtime verification is pending.

## Rich inline text

Rich text is supported in Label, H1–H6, P, Pre and Blockquote. Inside these
elements, inline names are contextual LBX syntax, not widget factories.
For example:

```cpp
inline auto Vocabulary(std::string word) {
  using namespace ladybyte::ui::declarative;
  return <P>
    Learn <Strong>{word}</Strong> with <Em>emphasis</Em>.<Br/>
    <Bdi dir="rtl">שלום</Bdi> <Mark>Review</Mark>
    <Abbr title="International Phonetic Alphabet">IPA</Abbr>
  </P>;
}
```

Nested formatting is supported, including adjacent text, UTF-8 expressions,
and an inline Span. The LBX compiler preserves spaces across rich markup
boundaries (collapsing markup whitespace runs to one space). Use explicit
string expressions inside Pre when exact whitespace matters. The Core LBX
profile and application-qualified custom components are unchanged.

The same tree is available to imperative and declarative C++:

```cpp
#include <ladybyte/ui.h>
#include <ladybyte/ui/declarative.h>
#include <ladybyte/core/rich_text.h>

using ladybyte::core::RichText;
using ladybyte::core::InlineTag;
auto rich = RichText::join("Read ",
    RichText::mark(InlineTag::Strong, RichText::text("this")),
    RichText::mark(InlineTag::Br),
    RichText::mark(InlineTag::Bdi, RichText::text("שלום"), {{"dir", "rtl"}}));

void setup(ladybyte::ui::Context& context) {
  auto& paragraph = context.createElement<ladybyte::ui::P>();
  paragraph.setRichText(rich);
}
auto description() {
  using namespace ladybyte::ui::declarative;
  return P().richText(rich);
}
```

| Inline names | Shared meaning / default native appearance |
| --- | --- |
| Strong, B | Bold |
| Em, I, Cite, Dfn, Var | Italic |
| Code, Kbd, Samp | Monospace |
| Small, Sub, Sup | Size and baseline adjustment |
| U, Ins, S, Del | Underline or strikethrough |
| Mark | Highlight |
| Q | Nestable quotation (native uses typographic English quotes) |
| Abbr, Data, Time | Semantic text with owned metadata |
| Span | Unstyled inline grouping |
| Bdi, Bdo | Unicode isolation or explicit direction override |
| Br, Wbr | Forced break or optional break |
| Ruby, Rt, Rp | Pronunciation annotations above paired text, with optional fallback delimiters |
| A | Underlined interactive hyperlink, real anchor on Web |

Supported inline attributes: A `href` (required), Abbr `title`, Data `value`, Time/Ins/Del
`datetime`, Q/Ins/Del `cite`, Bdi/Bdo `dir` (Bdo requires `ltr` or
`rtl`; Bdi also accepts `auto`). Metadata is stored in the shared tree
and projected to real DOM attributes; native tooltips and semantic
accessibility announcements for these attributes are not yet implemented.
Aside from the inline CSS attributes described below, other attributes, nested widgets, and children of Br/Wbr are rejected.

SDL uses a single Pango layout with retained glyph runs, preserving wrapping,
bidi paragraph direction and the existing CSS block font. AppKit and UIKit
use attributed native labels; actual Apple SDK builds and rendering are
pending platform testing. Web creates whitelisted HTML nodes with text
nodes, never HTML-string injection. Paragraph identity survives declarative
updates; `setText` replaces formatting. Rich text expressions read during
component rendering participate in the existing reactive state mechanism.

### Ruby pronunciation annotations

Use the contextual `Ruby`, `Rt` and `Rp` nodes in retained text blocks.
Ruby pairs each base phrase with its following reading; multiple pairs
may appear in one Ruby node.

```cpp
return <P>Study <Ruby>漢<Rp>(</Rp><Rt>かん</Rt><Rp>)</Rp>字<Rt>じ</Rt></Ruby>
          or <Ruby>中文<Rt>zhōng wén</Rt></Ruby>.</P>;
```

Imperative and declarative C++ share the same tree:

```cpp
auto reading = RichText::mark(InlineTag::Ruby, RichText::join(
    "漢", RichText::mark(InlineTag::Rt, RichText::text("かん")),
    "字", RichText::mark(InlineTag::Rt, RichText::text("じ"))));
paragraph.setRichText(reading);
```

Each reading requires preceding nonempty base phrasing. Rp is optional
fallback content around Rt and is not drawn by native ruby engines or
modern browsers. Rt and Rp are direct children of Ruby; nested Ruby and
line breaks inside a pair are rejected. An unannotated trailing base
remains ordinary text. Ruby base text participates in `plain()`, logical
UTF-8 offsets and bidi; pronunciation/fallback text is not part of that
logical string. Native layout treats each pair as an indivisible object
for wrapping and caret movement.

Web uses real ruby/rt/rp elements and the browser's ruby geometry.
SDL shapes each base and reading with Pango, centers the smaller reading
above its base and reserves the full width and height in paragraph
layout, including when the reading is wider than its base. AppKit/UIKit
project a Core Text ruby annotation and use Core Text for measurement and
drawing, not independent child labels. Core Text annotations have uniform
reading attributes (the first Rt run supplies font/color); native Apple
runtime validation still requires Xcode/device or simulator.

Limits: general
inline layout of independently mounted widgets, text selection and
accessibility parity remain separate work. The standalone Span container
retains its former horizontal panel API.

### Inline hyperlinks

`A` is a genuine inline link, not a separate Label or button in paragraph
layout. It requires a nonempty safe `href` and visible text; nested anchors
are rejected. A link may wrap a complete Ruby group; links inside a Ruby base or reading are not supported. Configure the owning text block's `onLinkActivated` handler
to let your application choose how to navigate:

```cpp
return <P onLinkActivated={[&](const ladybyte::ui::LinkActivated& event) {
  openLesson(event.href); // your own host/router callback
}}>
  Study <A href="/lesson/1"><Strong>Lesson 1</Strong></A>
  or <A href="#review">review</A>.
</P>;
```

Imperative C++ builds the same owned tree with
`RichText::mark(InlineTag::A, RichText::text("Lesson"), {{"href","/lesson/1"}})`.
Subscribe to `paragraph.events.subscribe<ladybyte::ui::LinkActivated>(...)`
and retain the returned connection. `LinkActivated.href` is the supplied
target and `index` is its zero-based document-order position. Programmatic
text updates do not activate links.

The renderer never launches a browser, external application, or navigation
on its own. HTTP(S) URLs without credentials, mailto targets, fragments and
relative paths are accepted; unsafe schemes, bare protocol-relative
URLs, ASCII whitespace, controls, backslashes and empty targets are rejected
at runtime before presentation. An application must still validate targets
appropriate to its own routing/network policy. The Web projection uses
real native anchors and intercepts click/default navigation to publish
the same activation event. SDL uses retained shaped-text selection regions
for wrapped/bidirectional pointer hit testing and individual Tab/Shift-Tab
focus positions; Enter or Space activates the focused link. AppKit/UIKit
project native focusable link controls over attributed runs. Their actual
Apple SDK build and runtime keyboard/accessibility behavior are pending
verification.

### Inline CSS

Phrasing nodes accept `id`, `class`, and `style` attributes (also as C++
expressions). These are not independent widgets; styles are computed before
shaping the single native paragraph. For example:

```cpp
return <P>
  <Style>
    strong { color: #193b80; }
    .term { font-size: 22px; --accent: #934525; }
    #current { text-decoration: underline; }
  </Style>
  Learn <Strong>this</Strong> word:
  <Span class="term" id="current" style="color: var(--accent)"><Em>{word}</Em></Span>
</P>;
```

Native uses the same simple selector cascade (type, class, ID, universal),
custom-property resolution, declaration order and nearest scoped stylesheet
boundary as widgets. Inline declarations override matched rules; the
paragraph's computed typography and custom properties flow into its inline
children. The shared inline property subset is `color`,
`background-color`, `font-family`, positive pixel `font-size`,
`font-weight: normal|bold`, `font-style: normal|italic` and
`text-decoration[-line]: none|underline|line-through` (the two lines can be
combined). CSS-wide values and var() work as on widgets. Web projects real
DOM attributes and uses browser CSS. Replacing the paragraph's stylesheet or
scope recomputes native glyph runs as well.

C++ may specify the same metadata with
`RichText::mark(InlineTag::Span, RichText::text("styled"), {{"class","term"},{"style","font-size:22px"}})`.
Runtime style attributes reject resource functions, unsupported inline
declarations, and regular !important. Native still supports only the
existing simple selector grammar and shared color syntax; rich inline layout
properties, complex decorations, and independent inline widget focus are
not part of this CSS subset. Native background colors are projected to
the glyph run, not full CSS box decoration stacking; Apple runtime
verification is still pending.


## Parity roadmap

Track element identity, children and attribute semantics, native projection,
Web projection, CSS, accessibility and platform verification separately.
An unavailable backend must be marked pending rather than claimed as
implemented. Existing controls can be reused rather than duplicated.

| Family | Scope / remaining work |
| --- | --- |
| Document | Window/Body implemented; remaining metadata extensions (initial Head, Title, Meta, Link, Style and Base are implemented) |
| Sections | h1–h6 text widgets and contextual rich text implemented; full native accessibility remains |
| Text | p, blockquote, pre, retained inline formatting, hyperlinks, ruby and CSS implemented; remaining native accessibility and mixed-widget flow |
| Forms | form, fieldset, legend, label, input (all supported standard types), select, option, optgroup, datalist, textarea, button, output, meter, progress, selectedcontent (experimental capability tracked separately) |
| Forms | [Form, Fieldset, Legend, associated Label, Output and Meter](Forms.md) |
| Lists | [Ul, Ol, Li, Menu, Dl, Dt, Dd](Lists.md), markers and reusable data-driven visible-window model |
| Tables | table, caption, colgroup, col, thead, tbody, tfoot, tr, th, td |
| Interactive | details, summary, dialog; shared focus, keyboard, overlays; experimental geolocation control is permission-gated |
| Media | [Image](Image.md) and [Picture and Source](Picture.md) with shared fallback selection; Map and Area remain; Audio, Video and Track deferred. |
| Graphics and embedded | [Canvas](Canvas.md) shared recorder and real browser canvas; SVG and MathML remain; object, embed, iframe require an explicit resource and security model |
| Templates/runtime | template, slot, script, noscript are nonvisual or runtime/document constructs; portable application logic remains C++/WASM |
| Legacy | Obsolete HTML tags are recorded as deprecated, not new recommended widgets |

For CSS, work from [MDN's CSS property index](https://developer.mozilla.org/en-US/docs/Web/CSS/Reference/Properties)
and track longhands, shorthands, values, computed behavior and projection
per backend. Prioritize cascade/selectors, box model, flow, Flexbox/Grid,
typography, paint, overflow, positioning, adaptive layout, transitions
and keyframes. This is a roadmap, not a claim that the properties all
work today. Native widget styling defaults remain platform-appropriate
unless author CSS overrides them.

See [Tables](Tables.md) for tabular data, shared fixed tracks and visible-row recycling.

See [Details and Summary](Details.md) for retained disclosure containers.
