# Document metadata

API reference: [Head](api:ui::document::Head) and [Context](api:ui::Context).

The HTML reference is [MDN document metadata](https://developer.mozilla.org/en-US/docs/Web/HTML/Reference/Elements#document_metadata). Document metadata is not a layout widget. Every Ladybyte Context has a
nonvisual `document::Head`, independent of the visible element tree.
Configure it with `setHead` before mounting the root. The metadata
remains associated with the Context when you replace or remount its
content. Clear the root first if you need to replace the head.

Use the matching Ladybyte LBX profile:

```cpp
#include <ladybyte/ui/declarative.h>

void mountPage(ladybyte::ui::Context& context) {
  using namespace ladybyte::ui::declarative;
  context.setHead(<Head>
    <Title>My application</Title>
    <Meta charset="utf-8"/>
    <Meta name="description" content="A Ladybyte application"/>
    <Base href="app://styles/"/>
    <Link rel="stylesheet" href="theme.css"/>
    <Style>main { padding: 12px; color: red; }</Style>
    <Link rel="icon" href="app://images/icon.png"/>
  </Head>);
  setContent(context, <Window><Body><Main><H1>Welcome</H1></Main></Body></Window>);
}
```

The same nonvisual API is available directly from C++:

```cpp
#include <ladybyte/ui.h>

void setup(ladybyte::ui::Context& context) {
  namespace doc = ladybyte::ui::document;
  context.setHead(doc::makeHead(
    doc::Title("My application"),
    doc::Meta("description", "Shared C++ document metadata"),
    doc::Base("app://styles/"),
    doc::Link("stylesheet", "theme.css"),
    doc::Style("main { padding: 12px; }")
  ));
  context.createElement<ladybyte::ui::Main>();
}
```

Bind the usual resource/stylesheet loaders before setting the native head
if it contains resources. The generated application already binds them.
The head is not a child of a Panel; it does not occupy space, participate
in focus or require mounting six invisible views.

## Metadata mapping

| LBX element | Shared behavior | Platform projection |
| --- | --- | --- |
| Head | Document metadata container | Native Context; browser document head |
| Title | One optional UTF-8 title | SDL window title, AppKit window title, UIKit view-controller title (no artificial title bar), browser document title |
| Meta | Named metadata, or the fixed UTF-8 charset | Retained on native; real named meta tags on Web, host's existing charset is preserved |
| Link | Packaged stylesheet or a single icon | Shared CSS loader on native and packaged CSS projected into style nodes on Web; a real browser favicon link. Native runtime icon override is not yet implemented; installed app icons remain configured by the host |
| Style | Resource-free author CSS, nested selectors, @scope, @media, document @layer and @property | Shared native cascade and browser CSSOM projection |
| Base | Canonical public package directory URI | Resolves relative head Link resources and explicit `context.head().resolve(...)` calls; does not replace the browser's real base URL |

The head's stylesheet order follows declaration order and comes after
global manifest/LBX styles and before scoped and inline element styles.
It uses each backend's existing [CSS subset](Styles.md); not every CSS
property or selector is implemented on native. For resource-dependent
CSS (images, font faces, imports) use a packaged Link stylesheet.
LBX Style captures literal CSS, and a braced C++ raw string expression is
also supported. A Style in Head is global; a literal Style nested in a
visual component is scoped to its parent. Document Head can register
supported custom properties and declare named, nested or anonymous layers:

```html
<Head>
  <Style>
    @layer base, theme;
    @layer theme {
      @property --accent { syntax: "<color>"; inherits: false; initial-value: green; }
      Label { color: var(--accent); }
    }
  </Style>
</Head>
```

See [registered custom properties](Styles.md#registered-custom-properties)
for supported native value types. Component-scoped runtime Style still
rejects registration and layer definitions.

## Resource and metadata policy

The fixed browser shell owns charset, viewport, script loading and Content
Security Policy. Head cannot override those host-controlled fields. Meta
allows named entries such as description, author and theme-color, not
HTTP-equivalent directives. Duplicate title, base, icon, charset and meta
names are rejected. Only the UTF-8 charset is accepted.

Base is a public `app://` or `builtin://` directory ending in a slash.
Relative links resolve under it; traversal, filesystem, HTTP(S), data
URLs, and other resource schemes are rejected. This is a Ladybyte resource
base, not an unrestricted HTML `<base>` URL; the browser shell deliberately
keeps `base-uri 'none'`. Native application configuration and browser
security boundaries are not changed by metadata.

Runtime Style is resource-free: no imports, URL-producing functions or
escaped resource names. Ordinary CSS comments, nested selectors and
standard `@scope` and `@media` are allowed. Document-global Head additionally permits
`@layer` and `@property`; other at-rules remain restricted. The ordinary
packaged stylesheet path performs resource substitution. Metadata is written as DOM text and
attributes, never interpreted as application-provided HTML. The Web adapter
removes its own head nodes and restores the original title on reset. It
rejects concurrent ownership of the same document head by different app
instances.

This is the initial static metadata slice; dynamic post-mount updates,
search-engine pre-rendered metadata,
additional Link relationships, and full native icon parity are separate
work.
