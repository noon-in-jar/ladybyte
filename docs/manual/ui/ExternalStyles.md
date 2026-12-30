# External styles

A UI context owns an ordered list of global stylesheet URIs. Each window
has a context. Register shared application styles in each window and append
window-specific styles there. The manager must outlive all bound contexts.
Keep attachment, layout, font registration and reload on the UI thread.

```cpp
ladybyte::resources::ResourceManager manager;
ladybyte::assets::registerLoaders(manager);
manager.vfs.mount("editor://", std::make_shared<ladybyte::resources::DirectoryMount>("theme"));
ladybyte::ui::Context context;
ladybyte::assets::bindStyles(context, manager);
auto parsed = manager.load<ladybyte::assets::Stylesheet>("editor://base.css");
context.attachStyleSheet(parsed->uri);
auto& panel = context.createElement<ladybyte::ui::Panel>();
panel.setStyleScope({"editor://panel.css"});
panel.setCssFrom("background-image: url(../logo.png)", "editor://views/home.css");
context.replaceStyleSheets({"editor://base.css", "editor://dark.css"});
context.detachStyleSheet("editor://dark.css");
panel.clearStyleScope();
```

Binding also enables [URI-backed Image widgets](Image.md) using the same resource manager.


Use `styleSheets()` and `styleScope()` to inspect attachments.
`attachStyleSheet` ignores an already attached canonical URI. Scope replacement
releases previous handles. An empty scope isolates the subtree. Clearing
it restores parent matching. A detached element retains the URI list and
reacquires resources on attachment. The last owner releases a weakly cached
parse. Persistent and LRU retention follow manager settings.
`assets::applyStyleSheet` replaces the context's external list with one URI.
Use `reloadStyleSheets()` after explicit manager invalidation.

## LBX

LBX extends C++ expressions. Declare dependencies before the markup that
uses them. Keep preprocessing includes separate.

```cpp
#include <ladybyte/ui/declarative.h>
@style "app://styles/main.css";
@style scoped "app://styles/components/card.css";

inline auto Card() {
  @style scoped "app://styles/views/details.css";
  using namespace ladybyte::ui::declarative;
  return <Panel class="card"><Label>Details</Label></Panel>;
}
```

Use double quotes, an absolute virtual URI and a semicolon. File declarations
apply to subsequent markup expressions in that translation input, including
multiple factories. Included files compile separately. Inside a C++ block
only scoped declarations are accepted. They end at the matching brace.
Keep directives outside preprocessor conditionals. Registration happens at
mount in tree order. A global persists until detached, even after unmount.
Scopes follow retained roots and each root in a sibling fragment. A stateful
component has one render root. Selectors match down to the next scope
boundary, excluding that root and its descendants. Stateful components
and nested factory tags in scoped markup establish boundaries even with
no sheets. An ordinary unannotated C++
factory returning markup is transparent. Use `setStyleScope({})` on native
subtrees that require isolation.

Theme defaults apply first. Context CSS, attached sheets in registration
order and nearest-scope sheets in declaration order share one cascade.
Specificity precedes source order. Inline declarations then widget setters
override author rules. Explicit CSS text color, font properties and custom
properties inherit across scopes. The engine supports selector lists, author `!important` and cascade layers;
unsupported properties and at-rules retain the documented backend limits.
Standard CSS style nesting is lowered before selector matching, keeping
the original declarations' resource origins and interleaved source order.
See [UI styles](Styles.md) for the value subset.

## References and loading

```css
@import "./palette.css";
@import url("builtin://styles/default.css");
@font-face {
  font-family: "UI";
  src: url(../fonts/regular.ttf) format("truetype");
  font-weight: 400;
  font-style: normal;
}
:root { --mark: url('../icons/mark.png'); font-family: "UI"; }
.badge { background-image: var(--mark); }
```

Imports precede rules; leading `@layer reset, theme;` statements can
establish order before the import list. Nested and repeated imports
contribute at each occurrence. `@import "palette.css" layer(theme);`
assigns the imported rules to a named layer, while `layer` without a name
creates a fresh anonymous layer. An imported file may establish nested
layers. Package imports may also use a media query list after the URL and
optional layer, for example `@import "wide.css" layer(theme) (min-width:700px);`.
An inactive conditional import does not establish its import layer, nor does
it apply declarations or register its names. Packaged child CSS is prepared
locally so it is available when viewport or supported host metrics change.
The `supports()` condition and runtime inline imports are still rejected.
The loader rejects imports that expand nested syntax,
face or image lists beyond 100,000 entries. Inspect `Stylesheet::imports`
for direct dependencies and `fonts` and `images` for static references.
A URL stored in a variable resolves from the consuming declaration after
substitution in the SDL resource adapter. Custom properties apply to supported
ordinary declarations, including whole-value and nested `var()` fallbacks;
see [custom properties and variables](Styles.md#custom-properties-and-variables).
Neither variable expansion nor fallback changes the resource mount policy.
Each declaration retains its own virtual URI, range and value. For
memory-backed CSS mount a MemoryMount and write CSS at a virtual URI.
Inline relative URLs need a base supplied to `setCssFrom`. For an in-memory
rule list without imports, use
`context.setStyleSheetFrom("panel { background-image: url(a.png); }", "editor://main.css")`.

Single quotes, double quotes and unquoted url() arguments support VFS
schemes including app, builtin, user, cache and application-defined mounts.
Only registered, accessible resources work. There is no native file or
network fallback. [Resource path rules](../resources/Resources.md) apply.
Use PNG backgrounds and a single OpenType or TrueType source per face.
Weight 400 or 700 and normal or italic select faces. Each matching
family alias (ASCII case-insensitive), weight and style is resolved
across the active global, document and nearest component sheets in
normal layer order; within the same layer, the later rule wins.
Unlayered faces outrank layered faces (see [CSS Cascade Level 5](https://www.w3.org/TR/css-cascade-5/#layer-order)). Higher-priority usable faces are
loaded first; failed or manual-only resources do not block fallback to
a lower-priority matching face or the native family. Rich inline text
retains the authored family alias through weight/style resolution.
The SDL adapter maps the winning resource to its Pango family name.
Different font files sharing an identical internal family name may still
collide in the native font map; exact physical face isolation, font
family lists, Unicode ranges and advanced descriptors remain typography
work. UIKit and AppKit bundled font-face registration is not implemented.
Pango registration requires
1.56 or newer, an extraction root and an extract_on_* policy. On macOS, the
text engine selects Pango's Fontconfig backend by default so registered files
are available; set `PANGOCAIRO_BACKEND` before constructing a UI context to
choose another backend. Fontconfig must be included in the Pango build.
Font decoding uses retained memory. Other URL-valued properties and SVG remain limited. The parser performs no resource I/O.

When a matching style is requested, the manager activates eligible packages
and shares decoded resources. Failures report diagnostics and leave an
empty image or native font fallback. Manual loading and manual mounting
remain restricted. On the UI thread poll once with all contexts sharing a
manager. Changed imports invalidate their parents. Invalid replacements
throw and preserve the previous rules in that context. Asset-only changes
reuse cached parses. Reload conservatively invalidates layout and paint
across the supplied contexts without remounting widgets.

[API Reference · ui::Context](api:ui::Context)
