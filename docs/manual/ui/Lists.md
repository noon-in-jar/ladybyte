# Semantic lists

API reference: [SemanticContainer](api:ui::SemanticContainer) and [VirtualListWindow](api:ui::VirtualListWindow).

`Ul`, `Ol`, `Li`, `ListMenu`, `Dl`, `Dt`, and `Dd` are shared
semantic containers. They retain their type and children in native code.
The Web backend projects them into real `ul`, `ol`, `li`, `menu`, `dl`,
`dt` and `dd` elements.

```cpp
#include <ladybyte/ui/declarative.h>

inline auto Tasks() {
  using namespace ladybyte::ui::declarative;
  return <Ol css="list-style-type:lower-alpha;gap:8px">
    <Li>Plan the lesson</Li>
    <Li>Practice vocabulary
      <Ul css="list-style-type:square">
        <Li>Greetings</Li>
        <Li>Numbers</Li>
      </Ul>
    </Li>
  </Ol>;
}
```

The same structure may be constructed without LBX:

```cpp
#include <ladybyte/ui.h>

void mountList(ladybyte::ui::Context& context) {
  namespace ui = ladybyte::ui;
  auto& terms = context.createElement<ui::Dl>();
  terms.createElement<ui::Dt>().createElement<ui::Label>("Hello");
  terms.createElement<ui::Dd>().createElement<ui::Label>("A greeting");
}
```

A list may own only `Li` children, and a description list may own only
`Dt` and `Dd` children. A description group can contain several terms
followed by one or more descriptions. Lists of other lists can be nested
inside `Li`; any ordinary layout element or text block can be placed in
a member. Member nodes must have the proper parent (not an independent
document root). Dynamic component children and reparenting are validated
when mounted. Description lists preserve author ordering, so applications
should supply valid groups rather than adding an incomplete term/description
sequence as a final document.

The LBX `Menu` with literal `Li` children becomes the semantic list;
`ListMenu` is the explicit shared builder name and is preferred for
dynamic list content. Existing `MenuBar`, title-bearing or expression-only
`Menu`, `MenuItem` and submenus retain command menu behavior.

Lists can host the [rich inline text](SemanticElements.md#rich-inline-text)
features inside a text block, including interactive anchors and Ruby
pronunciation annotations. The anchor stays inside the paragraph and can
receive keyboard focus; the marker remains outside the inline text layout:

```cpp
return <Ul><Li>
  <P onLinkActivated={[&](const ladybyte::ui::LinkActivated& e) { openLesson(e.href); }}>
    <A href="/lesson" style="--reading:#123456"><Ruby>漢<Rt style="color:var(--reading)">かん</Rt></Ruby></A>
  </P>
</Li></Ul>;
```

## Markers and CSS

Ordered lists count visible item nodes in retained child order; nested lists
start a separate counter. Hidden rows do not consume a counter, and
reordering does not recreate keyed children. Unordered lists and list menus
start with a disc marker. The marker is presentation, not an additional
retained UI widget or part of the author's text.

All renderers support `list-style-type` and the type-only form of
`list-style`: `none`, `disc`, `circle`, `square`, `decimal`,
`decimal-leading-zero`, `lower-alpha`, `upper-alpha`, `lower-latin`,
`upper-latin`, `lower-roman`, and `upper-roman`. Native reserves a
leading marker gutter independently of author padding and inherits marker
font and foreground. CSS of the item may override inherited list style.
Use the normal type selectors, e.g. `ol { list-style-type: upper-alpha; }`.
Explicit direction or inherited RTL mirrors marker geometry and description
indentation. Description terms and definitions use ordinary panel layout;
definitions are inset at logical inline-start.

Native marker indentation is an em-based column; Web uses normal CSS list
markers and inline padding, so exact pixel geometry can differ. The native
subset does not yet support custom marker images, `::marker` declarations,
`list-style-position`, or HTML counter attributes (`start`, `reversed`,
`value`). UIKit and AppKit source implementations use native marker labels
in their presentation wrappers; platform runtime verification requires an
Apple SDK/device. Browser-specific CSS beyond the supported portable subset
should not be assumed to have identical native behavior.

## Large data-driven lists

Static semantic lists retain their full child tree. For a large data
source, use the public `VirtualListWindow<Payload>` in
`<ladybyte/ui/list.h>`. It wraps the same visible-range and recycling
foundation used by native dropdowns. Fixed-size rows use constant-size
geometry, variable-height rows use a prefix index, and the payload pool
only contains visible rows. Overlapping rows retain their payload on a
one-row scroll.

```cpp
ladybyte::ui::VirtualListWindow<std::string> window;
window.fixed(10000, 24); // logical source count and row height
window.viewport(240);   // display area
window.scrollTo(24);    // application-controlled scroll offset
auto range = window.visible();
for (auto i = range.first; i < range.end; ++i) {
  const auto& text = window.row(i, [](std::size_t index) {
    return "Row " + std::to_string(index);
  });
  // Build/reconcile a keyed Li for this visible row only.
}
```

Use `start(i)`, `offset()` and `total()` to place the realized range in
a custom scroll presentation, or present the window with next/previous
controls as in the generated Feature Lab. Store logical selection/focus state
separately from recycled payloads; do not retain references after changing
the visible window. Call `clearRows()` when source contents change without
changing geometry. This is a shared view-model primitive, not an automatically
scrolling virtual list widget: the application supplies scroll input and
chooses how to mount the visible rows. Ordinary `Ul(ForEach(allRows, ...))`
continues to retain every supplied child in its normal semantic tree.
