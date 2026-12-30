# UI styles

Use [Context](Context.md) to style the tree and [Element](Element.md) to
override individual widgets. Ladybyte uses the [CSS parser](../css/Stylesheet.md)
and draws supported properties with its own renderer. SDL-specific
details are below; see [UIKit CSS foundation](#uikit-css-foundation) for the
iOS subset and [Web](../application/Web.md) for browser CSS.

```cpp
ui::Context tree;
tree.setStyleSheet(R"(
  * { color: #202734; font-size: 15px; }
  toolbar { padding: 6px 10px; }
  button { background-color: #edf2ff; border-radius: 6px; }
)");
auto& root = tree.createElement<ui::Panel>();
root.setCss("overflow: auto");
auto& bar = root.createElement<ui::Toolbar>();
auto& save = bar.createElement<ui::Button>("Save");
save.setCss("font-weight: bold; color: #174693");
```

## Defaults and precedence

[Theme](Theme.md) provides the default styles and interaction colors.
Plain elements and labels have a transparent background. Panels have a
light background. Toolbars add their own fill and padding. Buttons have
padding, a border, rounded corners and state colors.

The optional Material theme is also a defaults layer, including widget-specific
surfaces, outlines, indicators and interaction states; see [Theme](Theme.md)
for selection, tokens and current renderer limits. Theme defaults precede author CSS. Selectors compare the exact (ID, class/pseudo-class, type) specificity tuple. Later rules of equal specificity win. For selector lists only the most specific matching arm participates.
Inline declarations precede explicit widget setters. MenuBar retains its
independent theme and rejects inline CSS.

Each call replaces the previous sheet or inline declarations. Pass an
empty string to clear that layer. Invalid or unsupported declarations
throw `std::invalid_argument` and preserve the previous layer.

## Supported syntax

`html` and `:root` match the native Context document root. The Web uses the actual HTML root. [Semantic element types](SemanticElements.md) also have their own distinct lowercase selectors.

A rule can contain a compound or complex selector, or a comma-separated selector list. Choose `*`, `element`, `label`,
`button`, `panel`, `toolbar`, `checkbox`, `radiobutton`, `switch`, `slider`,
`spinbox`, `combobox`, `select`, `colorpicker`, `datepicker`,
`progressbar` or `separator`. Types match exactly. In-window overlays
use panel styles. Class (`.active`) and ID (`#title`) names are case-sensitive CSS identifiers; packaged stylesheets also accept escaped identifiers and literal Unicode. Combine a type, class and ID (e.g. `Button#save.active`), and multiple classes, in the same compound.
Use `setClasses({"active"})` and `setId("title")` on the element.
Use [focus pseudo-classes](FocusManager.md) alone or after one selector.
Example:

```css
Button.action, #fallback { color: red; }
.action.active { color: green; }
Button#save.action { border-radius: 8px; }
```

On an active button that does not have the fallback ID, the first arm has
only type + class specificity; the two classes win. An ID is stronger
than any number of classes. The same rules apply to retained inline text
(e.g. `span.highlight#word`) where its text properties are supported.
Invalid SDL selector lists reject an entire stylesheet replacement. Apple packaged sheets retain the existing warning-and-skip policy for unsupported rules; invalid inline scope/document rules reject the edit.
Runtime scoped Web styles apply their zero-specificity scope restriction to
every compound of every selector arm. Native Apple focus selectors project actual native focus; non-state arms in
the same list still apply.

Relationship combinators match authored parent and sibling order, not
visual order, focus order, or implementation-owned scrollbar/picker parts:
```css
Panel.settings Button { color: blue; }       /* any descendant */
Panel.settings > Button { padding: 8px; }    /* direct child */
Button.active + Label { color: green; }      /* next sibling */
Button.active ~ Label { font-weight: bold; } /* any later sibling */
:scope > Button { border-radius: 12px; }     /* direct child of scope root */
p strong > span.word { color: red; }          /* retained inline text */
```
Each complex arm sums its compounds' specificity. The shared matcher
walks right-to-left and memoizes repeated candidate decisions. A scoped
sheet matches its root and descendants only: its combinators cannot
climb above the nearest component boundary. Global rules may cross those
boundaries; inherited values still flow normally. Class/ID changes,
reparenting and sibling reordering update computed styles without
recreating controls. Apple projections use ordered retained placement
and refresh affected sibling styles, including native focus state. Web uses actual CSS combinators with widget aliases and a
zero-specificity transparent hop for Body's safe-area host. Web-specific
document/implementation elements and dynamic state may differ from
native semantics. Rich inline siblings skip plain text nodes; only
supported rich text properties are projected natively.

Tree-structural pseudo-classes follow the [MDN selector reference](https://developer.mozilla.org/en-US/docs/Web/CSS/Reference/Selectors) and the [CSS Selectors specification](https://www.w3.org/TR/selectors-4/#structural-pseudos):

```css
Panel > :first-child { margin-top: 0; }
Panel > :nth-child(2n + 1) { background-color: white; }
Panel > Button:nth-of-type(2) { color: red; }
Panel > Button:nth-last-of-type(1) { margin-bottom: 0; }
Panel > Label:empty { min-height: 12px; }
```

Supported: `:empty`, `:first-child`, `:last-child`, `:only-child`,
`:first-of-type`, `:last-of-type`, `:only-of-type`, `:nth-child()`,
`:nth-last-child()`, `:nth-of-type()`, and `:nth-last-of-type()`.
Indices are one-based; odd/even, integers, and signed `An+B` formulas
are evaluated over non-negative integer n (signed 32-bit coefficients and offsets). Each pseudo-class adds one
class-weight to specificity. Counts use retained authored elements
(including hidden ones), not layout/paint order, text nodes, or
implementation-owned control parts. Type counting uses the Ladybyte
widget type (so a CheckBox does not count as a Button on Web) or the
retained inline tag. Root is its own inclusive sibling. `:empty` checks
authored widget children and nonempty text/rich content; values,
placeholders, option/source metadata and internal picker/stepper/picture parts do not count.
Whitespace text is nonempty to match deployed browser behavior; the
Selectors 4 whitespace-only change is not enabled. The optional
`of <selector-list>` form of nth-child and nth-last-child filters
the authored siblings before counting. Browser-specific rules outside the portable subset may
differ from native. Changes in retained order and content recompute
styles; Apple portable projections apply ordered placement and affected
subtree invalidation, with actual device rendering still to validate.

### Attribute selectors

Attribute selectors use authored widget metadata, independent of layout or
internal platform control parts. They support existence, equality,
ASCII whitespace-separated token, hyphen-separated language-prefix,
prefix, suffix and substring matches. The optional `i` flag ignores ASCII
case; `s` explicitly preserves it. Attribute names are ASCII case-insensitive.
Portable default values are case-sensitive except enumerated values such as
direction. Empty strings match presence and equality but not substring operators.

```css
Button[data-state="Ready" s] { color: green; }
Button[data-tags~=primary][data-locale|=en] { padding: 8px; }
Button[data-state^=re i] + Label { color: blue; }
CheckBox[checked] { border-radius: 6px; }
```

Imperative C++:

```cpp
button.setDataAttributes({{"data-state", "Ready"}, {"data-tags", "primary save"}});
button.setDataAttribute("data-state", "Idle");
button.setDataAttribute("data-state", std::nullopt); // removes the attribute
```

LBX:

```html
<Button dataAttributes={ladybyte::ui::DataAttributes{{"data-state", "Ready"}}}>
  Save
</Button>
```

Custom attributes must be `data-*` names (ASCII letters, digits, dot,
underscore or hyphen in the suffix). Names are normalized to lowercase;
`data-lb*` is reserved for the runtime. An element permits at most 256
attributes, 128 bytes per name and 64 KiB of UTF-8 values. Duplicate names,
NUL values and invalid names are rejected before changes are applied.
Shared selectors additionally expose authored `id`, `class`, `name`,
explicit `dir`, `disabled`, `hidden`, toggle `checked`, and Details `open`.
Rich inline elements expose their authored attributes. Boolean presence is
based on the authored property, not inferred hidden/disabled ancestor state.
Namespaced selectors and arbitrary HTML attributes remain outside this
portable attribute subset. See the control state selectors below. On Web, Ladybyte
projects the shared boolean and direction attributes independently of
browser-owned state, and normalizes explicit `s` for known case-sensitive
attributes for browsers without the modifier. Native styles are recomputed
when retained metadata changes.

### Functional pseudo-classes

Following [Selectors Level 4](https://www.w3.org/TR/selectors-4/), native and
Web share nested selector lists, exact specificity and logical tree relationships.

```css
Button:is(.primary, #save) { color: green; }
Button:where(.compact, .primary) { padding: 8px; }
Button:not(.muted) { border-radius: 6px; }
Panel:has(> Button[data-state="Ready"]) { padding: 18px; }
Button:has(+ Label.warning) { color: red; }
Panel > Button:nth-child(2 of Button.active) { color: blue; }
Panel > :nth-last-child(odd of Button, Label.active) { margin: 4px; }
```

- `:is()`, `:not()` and `:has()` contribute the maximum specificity of
  their argument list, even if a different argument matches. `:where()`
  contributes zero. A filtered nth-child contributes one class-weight plus
  the maximum specificity of its filter.
- `:is()` and `:where()` ignore invalid selector arms; `:not()`,
  `:has()` and nth-child filters are strict. Nested `:has()` and
  pseudo-elements in these arguments are unsupported. Portable selector
  nesting is limited to 16 levels.
- `:has()` evaluates descendant, child, next-sibling and later-sibling
  relative selectors from the retained anchor, including rich inline content.
  Scoped rules cannot inspect ancestors or siblings outside the component.
  Web projects nested widget types and logical authored children without
  adding specificity; the Body safe-area host is transparent.
- Native matching caches node lookups and nested results within a query.
  Pathological queries exceeding the bounded one-million-decision budget
  do not match instead of crashing the UI. Apple portable projections use
  conservative whole-tree refresh for potentially relational changes.
  Actual Apple device rendering remains to be verified.
- Other dynamic state pseudo-classes and browser-only document/content features
  remain separate stages. Packaged Web CSS can recognize browser-specific
  selector arms beyond the native subset; runtime scoped rules restrict
  nested arguments to the portable grammar.

### Language selectors

The logical document has a default content language, and each authored
widget can override or inherit it. Match [language ranges](https://www.w3.org/TR/selectors-4/#the-lang-pseudo)
in CSS, including comma-separated alternatives, case-insensitive subtags,
quoted extended wildcards, and the empty string for unknown language.
The matcher uses [RFC 4647 extended filtering](https://www.rfc-editor.org/rfc/rfc4647#section-3.3.2)
on supplied BCP 47 tags. Supply canonical tags; registry-based alias/extlang
canonicalization is not performed.

```cpp
context.setLanguage("de-Latn-DE");
element.setLanguage("fr-CA");
element.setLanguage(std::nullopt); // inherit
element.setLanguage("");          // authored unknown language
```

```lbx
<Panel lang="de-Latn-DE">
  <Label lang="fr-CA">Bonjour</Label>
  <Label>Guten Tag</Label>
</Panel>
```

```css
Label:lang(de-DE, "fr-*") { color: green; }
Label:lang("*-Latn") { font-size: 15px; }
Label:lang("") { color: gray; }
Label[lang="fr-CA"] { padding: 8px; }
```

Language inherits across scoped-style boundaries and retained reparenting.
`[lang]` matches only authored attributes, not inherited language.
The Web backend projects the same extended language filter using internal
selector metadata; it does not depend on browser support for Selectors 4
wildcards and lists. The public HTML `lang` attribute remains available for
accessibility. Rich inline C++ nodes can author `lang` through their
attribute list; LBX inline-node attributes require a separate compiler
update. This does not change direction or the per-paragraph first-strong
text algorithm.

### Semantic direction pseudo-class

Following [Selectors Level 4](https://www.w3.org/TR/selectors-4/#the-dir-pseudo),
`:dir(ltr)` and `:dir(rtl)` match the semantic direction, not the computed CSS
`direction` property. They carry one pseudo-class specificity weight and
can be used in relational, scoped and functional selectors.

```lbx
<Panel>
  <Label>فارسی</Label>
  <TextInput placeholder="Type in either direction"/>
</Panel>
```

```css
Label:dir(rtl) { color: green; }
TextInput:dir(rtl) { padding: 8px; }
Panel:has(> TextInput:dir(rtl)) { border-color: green; }
```

The context direction follows localization via `bindDirection`. Widget
`setDirection` / LBX `dir` overrides the authored subtree. Otherwise Label,
semantic text and text editors use the first strong Unicode scalar (L, R
or AL); neutral text inherits the context. Password editors never expose the
direction of their secret value to selectors. Rich inline BDI isolates
resolve their own direction, and ruby annotations do not determine their
text host’s direction. Native uses a generated Unicode 17 Bidi_Class table
([UCD](https://www.unicode.org/Public/17.0.0/ucd/extracted/DerivedBidiClass.txt));
Web projects the same logical semantics using its browser Unicode data.
CSS direction overrides affect rendering only, and the per-paragraph bidi
layout algorithm remains independent of this element-level selector. Browser
Unicode-version differences may affect scripts newly assigned in Unicode 17.

### Open and modal state selectors

Following [Selectors Level 4](https://www.w3.org/TR/selectors-4/) and the
[HTML popover state](https://html.spec.whatwg.org/multipage/semantics-other.html#selector-popover-open),
`:open` matches expanded Details, open Dialog, and an open ComboBox or
Select picker. `:popover-open` matches the authored Popup/Popover contract,
not a general Portal, a dialog, or a private picker implementation. `:modal`
matches an open modal Dialog. These selectors carry one pseudo-class weight.

```lbx
<Details>
  <Summary>Show explanation</Summary>
  <Label>Retained content</Label>
</Details>
<ComboBox items={std::vector<std::string>{"One","Two"}}/>
```

```css
Details:open { border-color: green; }
ComboBox:open { border-radius: 12px; }
Popover:popover-open { padding: 12px; }
Dialog:modal { border: 2px solid #810100; }
```

The retained native contracts update style as disclosure or picker state
changes. A closed ancestor suppresses a nested overlay; a deferred exit
animation is not an open popover. Dialog[open] and Details[open] match the
authored open flag, while `:popover-open` and `:modal` represent the
mounted presentation. The native Apple picker adapters report the actual
open/close transitions including OS dismissal. Web uses real browser
`:open`, `:popover-open` and `:modal` with logical widget guards. Browser
versions without the relevant pseudo-class are not certified.

Platform-specific ColorPicker, DatePicker, FileInput and editor-suggestion
popup state are intentionally deferred: their native system presentations
do not yet expose a unified open lifecycle. Actual Apple device presentation
and accessibility remain to be tested.

### Editor state pseudo-classes

Following [Selectors Level 4](https://www.w3.org/TR/selectors-4/#input-pseudos),
`:required` and `:optional` apply to Ladybyte TextInput and TextArea, which
expose the shared required flag. A disabled or read-only editor retains its
authored required state; other widgets with no required API match neither.

```lbx
<TextInput required placeholder="Username"/>
<TextArea readOnly value="Review notes"/>
```

```css
TextInput:required { padding: 8px; }
TextInput:optional { padding: 6px; }
TextInput:read-only { background-color: #eeeeee; }
TextInput:read-write { border-radius: 8px; }
TextInput:placeholder-shown { color: #777777; }
Panel:has(> TextInput:required) { border-color: #006600; }
```

TextInput, TextArea and SpinBox are read-write when effective enabled state
allows editing and the authored read-only flag (where available) is false.
Other retained widgets and rich inline nodes are read-only. The boolean
attribute selectors `[required]` and `[readonly]` match only authored
editor flags, not ancestor disablement.

`:placeholder-shown` follows a nonempty hint and empty displayed editor
value. Native temporal text editors can display a hint, while a browser's
native temporal picker does not show a text placeholder. SDL and the browser
track live editing. Apple adapters project displayed text emptiness,
including marked text, without exposing its contents. Actual Apple IME,
selection and rendering still require device verification. None of these selectors calls a user-supplied
validator.

### Validity selectors

`:valid` and `:invalid` use the shared committed-value constraint snapshot,
not a platform's private editor or a callback during style resolution.
TextInput and TextArea evaluate requiredness, typed syntax and grapheme limits.
Disabled and read-only editors are not candidates for these CSS selectors.
Form and Fieldset aggregate the eligible authored descendant editors (including
nested component scopes). Any known invalid editor makes the group invalid;
if none is invalid but any is unknown, the group matches neither state.
An empty group is valid. These are CSS states, not a change to the existing
application-local submission API.

```css
TextInput:invalid { border: 2px solid #810100; }
TextInput:valid { border: 2px solid #006600; }
Form:invalid { border-color: #810100; }
Panel:has(> TextInput:invalid) { padding: 12px; }
```

Custom validators remain edit filters. Configuring a predicate or assigning
a value never invokes it. When built-in constraints pass but a custom predicate
has not been evaluated for the current snapshot, neither validity selector
matches. An accepted edit or explicit `checkValidity()` publishes the result;
after a programmatic value or constraint change, call `checkValidity()` to
refresh a custom predicate. Call it again when the predicate's external state
changes. Rejected edits and uncommitted IME text do not replace the committed
snapshot. Undo/redo in SDL invalidates the custom result until checked again.

Web uses the same WASM-derived snapshot rather than different browser email,
grapheme-length or custom validation rules; raw non-Ladybyte elements retain
browser CSS behavior. UIKit and AppKit receive only the state, not the
predicate or a new copy of the input text. Device testing remains outstanding.
Validation contracts for other control types remain separate stages.

`:user-valid` and `:user-invalid` additionally require significant interaction
with TextInput or TextArea (not Form or Fieldset). Ladybyte records a committed
user edit, Enter submission or application-local form submission attempt.
After an attempt all eligible editors are marked, even if submission stops at
the first invalid field. Uncommitted IME text, a rejected edit, initial state,
silent assignment and explicit `checkValidity()` alone do not mark interaction.
A touched editor remains touched across programmatic modifications, including
an unknown custom validation snapshot. Form reset clears the flag before
publishing the existing FormReset event; it does not overwrite app-owned
values. Calling `setValidationInteracted(false)` explicitly resets one editor.
Disabled/read-only editors match neither user validity state.

```css
TextInput:user-invalid { border: 2px solid #810100; }
TextInput:user-valid { border: 2px solid #006600; }
```

### Numeric range selectors

Following [Selectors Level 4](https://www.w3.org/TR/selectors-4/#range-pseudos),
`:in-range` and `:out-of-range` apply to enabled Slider and SpinBox controls.
Slider values always clamp to their finite bounds. In SpinBox, the displayed
uncommitted decimal draft is compared against the inclusive bounds. A finite
value beyond either bound is out-of-range; an incomplete, malformed,
unrepresentable or marked-composition draft matches neither. These are numeric
bounds, not step-grid or custom form validity checks. ProgressBar, Meter and
controls without a numeric range contract match neither.

```css
SpinBox:in-range { border: 2px solid #006600; }
SpinBox:out-of-range { border: 2px solid #810100; }
Panel:has(SpinBox:out-of-range) { padding: 8px; }
```

Draft state changes do not emit ValueChanged or alter the bound value. Return
commits and clamps a finite decimal, Escape or lost focus restores the
committed value, and a changed programmatic value replaces the draft.
Changing only the bounds reclassifies the current draft. Native SDL's empty
draft restores the committed display; native text fields and Web can display
an empty draft. Apple adapters project only the range classification and
retain native input/IME behavior; actual device interaction remains pending.
Date/time editor ranges and additional form constraint APIs are deferred until
their shared contracts exist.

### Focus state selectors

`:focus` matches the authored owner; `:focus-within` includes the owner and
its logical ancestors. `:focus-visible` follows platform focus indication
policy, including keyboard navigation. Composite SpinBox uses the native
editable field's real focus, not a second focusable wrapper. Retained
reordering, removal, disablement and modal/hidden subtree changes invalidate
affected selectors.

SDL uses the existing FocusManager and its origin-based focus-visible rule.
UIKit maps the real first responder or UIKit focus-engine item to the
nearest authored control after the native event loop processes input.
Native text editing and focus-engine navigation request focus-visible
styling. AppKit maps the key window's first responder (including its shared
NSTextField field editor) to the authored control, with keyboard versus
pointer modality and native text editing determining focus-visible.
The observers run at native event-loop boundaries rather than a polling
timer, and are removed with the host. Apple actual keyboard/pointer and
device rendering tests are still required.

Web retains the browser's real focus and focus-visible heuristic, projecting
the internal SpinBox field onto the authored SpinBox for scoped and packaged
CSS. Browser focus-within follows actual nested DOM views. These selectors
do not by themselves add the full SDL FocusManager traversal API to portable
backends.

```css
SpinBox:focus { padding: 8px; }
SpinBox:focus-visible { border-radius: 12px; }
Panel:focus-within { border-color: #17479a; }
```

### Pointer interaction selectors

The [Selectors Level 4 user-action selectors](https://www.w3.org/TR/selectors-4/#useraction-pseudos)
distinguish designation from primary press. SDL and Web now support
`:hover` and `:active` on authored widget boxes, including noninteractive
boxes such as ProgressBar. Inclusive ancestors match up to the presentation
top layer. Scoped CSS, sibling tests, and relational selectors use the same
state.

```css
Label:hover { border-radius: 13px; }
Label:active { border-radius: 21px; }
Panel:has(> Label:hover) { padding: 8px; }
```

SDL keeps the CSS hit target separate from control event routing and theme
capture. The primary press retains its authored target until release,
cancellation, removal, or a blocking presentation. Hover respects the
visible/clipped layout and is re-evaluated after layout changes; each layout
transaction latches its observation so a geometry-changing rule cannot cause
an unbounded feedback loop. SDL3 touch-generated mouse events provide active
state without persistent hover; keyboard presses do not simulate pointing
device input. Web uses actual browser pseudo-classes for packaged and scoped
CSS.

The UIKit application observes actual primary touch/indirect-pointer events
before dispatch and leaves UIKit's original dispatch intact. A native
hover recognizer supplies pointing-device movement independently of touch;
touch alone does not leave a hover highlight. The generated iOS host opts
into indirect input events on older supported iPadOS versions. AppKit observes
local primary mouse events and native tracking-area notifications; it also
checks the actual primary button state at event-loop boundaries because native
controls can consume release events in tracking loops. Both adapters map
visible native view boxes to retained authored owners without enabling
disabled controls or intercepting their events. Style updates occur after
native dispatch; lost window focus, cancellation, hidden/removed owners and
blocking modal presentation clear the appropriate state. The portable shared
Apple evaluator has tested inclusive ancestry, reparenting, top-layer
boundaries and teardown. Actual Xcode builds, iPad pointer hover, iPhone touch
and AppKit native interaction still require device verification.

Native hyperlink fragment designation is covered below. Arbitrary non-link
inline fragments, native system picker interaction and additional
document-specific interaction states remain separate work.

### Basic generated text pseudo-elements

The first generated-content implementation supports `::before` and
`::after` on Label and semantic text blocks (H1–H6, P, Pre,
Blockquote and the other semantic text types). On these native text hosts
a CSS string is shaped with the actual caption, inherits the caption font
and can have an independent color:

```css
Label.status::before { content: "["; color: #006600; }
Label.status::after { content: "]"; }
Label.status.active::after { content: " ✓"; color: #006600; }
```

Consecutive CSS strings concatenate. Custom properties and `var()` may
supply strings or color. `content: none` and `normal` remove the
decoration. Specificity includes the pseudo-element type weight; scoped,
attribute, structural and state rules match the originating element, not
a fake authored widget. Generated text does not change `text()`,
`:empty`, child indexing, form values or focus identity. SDL shapes the
presentation together with the caption; UIKit and AppKit project native
attributed captions (actual Apple device verification pending).
The browser uses real pseudo-elements, with scoped qualifiers on the
originating element. Default text and explicitly set accessibility names
remain owned by the originating widget.

Plain and rich text hosts support literal strings and color (including
inherited color). A decoration around a rich paragraph is shaped with its
authored runs, including Ruby base/reading objects. Its measured UTF-8
prefix length is added to native link and inline hit ranges; the Apple
UTF-16 ownership map reserves unowned entries for the generated prefix
and suffix. Authored link indices, text, inline ordinals and Ruby local
row offsets remain unchanged. This covers decorations around the rich
host; generating on an individual inline child such as Strong or Rt is
separate work.

Button captions also accept ::before and ::after strings and color:

    Button.save::before { content: "[ "; color: #116655; }
    Button.save::after { content: " ✓"; color: #123456; }

SDL shapes and paints the combined caption in the existing button.
UIKit and AppKit project the caption onto the existing native button
configuration/title, preserving its bezel, enabled state, explicit
accessibility name and single activation target. A generated caption
never changes the authored button label, role, child index or click
handler. The browser uses its standard button pseudo-elements. Independent
box geometry and custom control indicators (checkbox/radio/switch) are
not part of this caption slice; actual Apple runtime verification is
pending.

### Placeholder text color

TextInput and TextArea accept ::placeholder with an independent color:

    TextInput::placeholder { color: #116655; }
    TextArea::placeholder { color: var(--muted, #777777); }
    TextInput:read-only::placeholder { color: currentColor; }

This styles the hint, not the editor's entered text, IME composition,
selection, or value. Selector specificity and scoped stylesheet guards
apply to the originating editor. The pseudo-element color overrides
Ladybyte's existing native placeholder-color declaration; when no pseudo
color is specified that property and the theme defaults are unchanged.
Literal colors, custom properties, currentColor, inherit and unset are
supported; invalid computed colors inherit the editor's color instead
of resurrecting an earlier pseudo declaration. Full cascade-wide
keywords, priority, font-specific placeholder formatting and opacity
remain separate stages. SDL paints the hint layout, Apple uses its
native placeholder presentation and Web uses the browser pseudo-element.
Apple device verification is pending. Keep a separate accessible label
for the input and sufficient hint contrast; see
[MDN's placeholder reference](https://developer.mozilla.org/en-US/docs/Web/CSS/Reference/Selectors/::placeholder).

### List marker color

The native marker of Li inside Ol, Ul and Menu can be styled independently
of its authored text, with the standard ::marker selector:

    Ol > Li::marker { color: #116655; }
    Ol > Li:first-child::marker { color: var(--accent, #992233); }

SDL paints the existing measured marker with the resolved color; UIKit
and AppKit color their native marker labels. Reordering, hidden rows,
RTL and list-style-type continue to use the original numbering and
gutter behavior. The marker is not a child, focus target or replacement
for the authored label. A currentColor or inherited result uses the
originating list item's color; list-style-type:none still suppresses
the marker. The Web target keeps the real browser list marker and
scoped CSS selector. Custom marker strings/counters, font-specific
marker metrics and Summary disclosure marker styling remain separate
work, as does actual Apple device verification. See
[MDN's marker reference](https://developer.mozilla.org/en-US/docs/Web/CSS/Reference/Selectors/::marker).

### Modal dialog backdrop color

A modal Dialog supports the standard ::backdrop background color:

    Dialog:modal::backdrop { background-color: #12345680; }
    Dialog.confirm::backdrop { --scrim: #81010055; background-color: var(--scrim); }

The backdrop is a viewport-sized paint immediately below its modal,
including the display's safe-area strips. Each open modal owns a
separate backdrop. The paint does not replace the dialog background,
alter its focus trap, change outside-dismiss rules or become an authored
child. Even a transparent backdrop preserves the existing modal input
barrier. CSS applies when the Dialog is actually presented modally;
a nonmodal Dialog paints no backdrop. SDL and UIKit keep their prior
default modal dimming when there is no authored color; AppKit adds a
passive native view for an authored backdrop without changing the prior
default. The backdrop inherits custom properties and foreground from its
originating widget according to [CSS Positioned Layout 4](https://drafts.csswg.org/css-position-4/#backdrop). Explicit background inheritance copies the computed
background token. An invalid computed background color is transparent. The browser uses its real top-layer modal dialog
backdrop. Nonmodal popover/fullscreen backdrops, other backdrop paint
and geometry, and actual Apple-device rendering remain separate work.
See [MDN's backdrop reference](https://developer.mozilla.org/en-US/docs/Web/CSS/Reference/Selectors/::backdrop).

Ordinary stack containers (Panel, Toolbar, Form, and semantic
containers Div through Figcaption except Span) additionally own two
separate presentation boxes in their stacking direction:

```css
Panel.card::before { content: ""; padding: 6px; background-color: #123456; }
Panel.card::after { content: "Footer"; padding: 3px; color: white; background-color: #006600; }
```

Even an empty string creates a box with its padding; `none` or
`normal` removes the box and its spacing. Stack gaps, intrinsic text
size, RTL, scroll extents and authored children use ordinary stack
layout. These are first/last items of the existing child stack, not a
replacement for general CSS normal flow or the separate legacy panel
heading area. Generated boxes are decorative presentation objects, never
focusable authored children: native accessibility traversal continues
to address the authored widgets. UIKit uses native arranged views;
AppKit uses native labels in the existing stack layout; SDL records
box background and text drawing. Native Apple runtime remains pending.
Physical/logical padding, background-color, preferred/min/max dimensions,
and circular or elliptical border radii are supported on explicitly typed
ordinary container selectors. Percentages use the originating container's
definite content-box axes for dimensions, its inline width for padding,
and the generated box's own used border box for corner radii. For example:

```css
Panel.card { width: 240px; height: 160px; padding: 10px; }
Panel.card::before {
  content: ""; inline-size: 50%; block-size: 25%;
  padding: 5%; border-radius: 50%; background-color: #810100;
}
```

With a 220 × 140 content box, the generated item's border box is
110 × 35, its padding is 11px on each edge, and its horizontal and
vertical corner radii are 55 × 17.5. Resizing recomputes these values;
indefinite references use auto preferred dimensions, zero percentage
minimum/padding and no percentage maximum until a definite axis exists.
Logical aliases respect the originating direction. Dimensions
use the Ladybyte border-box convention; zero/empty content retains its
specified size and padding. Type-less selectors can use content and
color but not box-only declarations. This avoids applying an unsupported
frame style to a plain text host.

Other control chrome, root/window and specialized table/list/disclosure
containers, independently generated inline children and Ruby annotations,
font overrides, generated margins,
borders, positioning, images, `attr()`, counters, quotes and accessibility
alternative text are later stages. Explicit unsupported native origin
types and declarations are rejected (packaged Apple rules retain their
warning/skip behavior). The browser already offers broader CSS behavior;
those extras do not yet imply native parity.

### Form choice selectors

`:default` matches the first authored submit-role Button in a Form's
logical tree order, including disabled or hidden buttons. Reordering,
role changes and removal update that selection. It does not change
Ladybyte's existing direct Form submission/validation event contract.
For CheckBox and RadioButton, `:default` matches the authored default
checkedness rather than the live value. A constructor's initial checked
argument seeds this default. Change it with `setDefaultChecked(bool)`,
or in C++ declarative UI with `.defaultChecked(true)` /
`.bindDefaultChecked(state)`. In LBX, `defaultChecked={initial.get()}`
is a normal reactive expression. Setting the default does not change
checkedness, exclude radio peers, emit a change event, or alter the
application-owned FormReset contract. `:default:checked` requires both
states; a default can also be mixed or part of an indeterminate radio
group. Contextual Option row defaults need an authored picker-row style
model, tracked separately.

`:indeterminate` matches an unchecked RadioButton only when none of its
direct logical siblings in the same Ladybyte radio group are checked.
Groups remain scoped to their direct parent; changing a checked peer's
group, value or parent recomputes affected peers without emitting extra
change events. Disabled checked radios still count as checked. An
unselected stand-alone radio has an indeterminate group.

CheckBox also has an explicit independent mixed presentation
(`setIndeterminate(bool)`, `indeterminate()`). This is not a third
boolean value: checkedness remains stored and programmatic setters are
silent. Genuine pointer, keyboard or associated-label activation clears
mixed and toggles the underlying checkedness. Following
[Selectors Level 4](https://drafts.csswg.org/selectors-4/#checked-pseudo),
`:indeterminate` takes precedence over `:checked` on a mixed checkbox,
including when its underlying checkedness is true. The authored
`[checked]` flag still reflects that stored boolean. Switch remains
binary. ProgressBar matches `:indeterminate` only with explicit unknown mode; determinate zero remains zero. Contextual option-row semantics are separate work.

```css
Button:default { border-radius: 17px; }
CheckBox:default:checked { border-radius: 23px; }
RadioButton:default { padding: 11px; }
RadioButton:indeterminate { border-radius: 19px; }
CheckBox:indeterminate { border-radius: 21px; }
ProgressBar:indeterminate { border-radius: 19px; }
Panel:has(> RadioButton:indeterminate) { padding: 8px; }
```

SDL and the shared Apple evaluator resolve these selectors against the
authored tree. Web mirrors that tree's form order and direct radio groups
rather than adopting incorrect browser-global radio grouping or using
the generated DOM placement of portals. Native Apple-device verification
remains pending.

### Hyperlink selectors and pointer fragments

A validated rich-inline `A` is an application-owned navigation request. The
[Selectors 4 link pseudo-classes](https://www.w3.org/TR/selectors-4/#the-any-link-pseudo)
match its actual safe `href`. Ladybyte intentionally treats every authored
link as unvisited: `:any-link` and `:link` match the same retained anchor,
and `:visited` does not match it. This is the privacy-preserving behavior
allowed by Selectors 4; no browsing history is queried, saved or inferred.
Web uses the real browser anchor while projecting authored `:link` to
`:any-link` and excluding authored anchors from `:visited`. Link
activation still emits `LinkActivated`, never an implicit navigation.

```css
A:any-link { color: #123456; }
A:link { color: #234567; }
A:hover { color: #345678; }
A:active { color: #456789; }
P:has(A:hover) { border-radius: 13px; }
```

SDL designates individual anchors using the same shaped UTF-8 selection
fragments as link activation, including wrapped lines and bidirectional
text. UIKit/AppKit use the existing native CoreText link-button fragments
rather than the enclosing bounding union. The shared retained selector
tree marks the designated anchor and its containing inline elements,
not neighboring anchors. Press remains latched to that exact anchor until
release/cancellation; replacing the rich tree clears the old ordinal.
Scope boundaries, relational selectors and actual browser hover/press
are supported. The Apple native bridge source uses actual native view
fragments; portable evaluator tests pass, actual Xcode/device testing
remains pending.

Keyboard traversal and pointer selection also designate the actual focused
anchor. The [CSS focus selectors](https://www.w3.org/TR/selectors-4/#the-focus-pseudo)
distinguish the anchor from its paragraph: the paragraph and containing
inline nodes match `:focus-within`, not `:focus` merely because they contain
a focused link. The existing native focus owner and default focus
indicator remain unchanged. Tab and Shift+Tab between two links update
scoped CSS and relational selectors without recreating the paragraph.
UIKit/AppKit map the actual native link button's focus to its retained
anchor ordinal; Web uses the real browser anchor.

```css
A:focus { color: #806020; }
A:focus-visible { color: #713abc; }
P:has(A:focus-visible) { border-radius: 21px; }
```

SDL also designates non-link inline nodes, using retained preorder
identities and postorder UTF-8 ranges traced by the same rich-text
flattening used for layout. Equal paint styles may coalesce text runs but
never coalesce the authored identities. Shaped rectangles are cached for
the arranged layout; a pointer over a nested word designates that word
and its containing inline elements, not adjacent words. Wrapped and
bidirectional ranges use the actual text layout selection fragments.
A ruby group remains one atomic caret/selection unit. Pointer designation
also uses row-local authored ranges for the independently shaped base
and reading. The rectangles use the same centered row origins as the
drawn glyphs. Nested formatting in a reading receives pointer state
before the containing Rt and Ruby; native fallback Rp delimiters are
not painted or hit targets. Separate groups, wrapped lines and RTL
glyph order retain their own positions.

```css
Strong:hover { color: #116655; }
Strong:active { color: #992233; }
P:has(Strong:hover) { border-radius: 19px; }
```

Web uses real browser inline boxes. When pointer-state rules are present,
UIKit and AppKit map the shared UTF-8 ranges to UTF-16 indices and retain
that ownership as one uniform attributed-string metadata value, without
splitting equal-style runs. Rich text with authored ranges uses the same
Core Text frame constraints for measurement, drawing and pointer geometry.
[Core Text's original glyph string indices](https://developer.apple.com/documentation/coretext/ctrungetstringindices%28_%3A_%3A_%3A%29)
identify the innermost retained inline node. Per-glyph advance rectangles
are clipped to the text bounds and cached; a ligature or combining cluster
remains indivisible and uses its originating character. Anchor controls
still own native activation and focus. Hover and a latched primary press
carry independent authored ordinals; replacement and removal clear them.
For ordinary rich text without pointer-state rules the previous drawing
path remains unchanged.

For example:

```css
Ruby Strong:hover { color: #116655; }
Rt:hover { color: #713abc; }
Rt:active { color: #992233; }
P:has(Rt:hover) { border-radius: 17px; }
```

SDL and the browser designate individual reading and base-row children.
Apple uses each base child's UTF-16 ownership and bounds its glyph
rectangles to the base font metrics when a ruby annotation is present.
Apple's [native ruby API](https://developer.apple.com/documentation/coretext/ctrubyannotationcreatewithattributes%28_%3A_%3A_%3A_%3A_%3A%29)
accepts a uniformly attributed reading string, not an independently
retained attributed row. We do not infer reading-child hit rectangles
from the base or claim that all of the reading's own styles are drawn.
Independent Apple annotation layout, typography and hit geometry remain
explicitly scheduled for Stage 04. UTF-16 ownership and the retained
Apple evaluator are tested; the actual Objective-C++ adapters require
Xcode/device verification. No synthetic browser history or generic
layout engine is introduced.

### Control state pseudo-classes

Following the [CSS enabled/disabled](https://developer.mozilla.org/en-US/docs/Web/CSS/Reference/Selectors/:disabled)
and [checked](https://developer.mozilla.org/en-US/docs/Web/CSS/Reference/Selectors/:checked)
selectors, SDL, the Apple shared style evaluator and Web support retained
widget state with one pseudo-class specificity weight each.

```css
Button:enabled { color: green; }
Button:disabled { color: maroon; padding: 12px; }
CheckBox:checked + Label { color: green; }
Panel:has(> Switch:checked) { padding: 18px; }
```

- `:enabled` and `:disabled` match Button, CheckBox, RadioButton, Switch,
  Slider, SpinBox, ComboBox, Select, TextInput, TextArea, ColorPicker,
  DatePicker, FileInput and Fieldset. An ordinary Panel or Label is not a
  form control. A disabled Ladybyte container disables every descendant
  control, including across component style boundaries. This follows the
  shared widget model rather than HTML's fieldset/legend exception.
- `:checked` follows the actual shared toggle value on CheckBox,
  RadioButton and Switch. A native browser option is not a separate
  authored Ladybyte widget. Web-specific raw selectors may still address
  such browser-only elements.
- `[disabled]` and `[checked]` remain authored attribute selectors.
  A Button beneath a disabled Panel matches `Button:disabled`, but does
  not match `Button[disabled]` unless explicitly disabled itself.
- Changes to enabled or checked state invalidate related styles, including
  nested functions, sibling/ancestor dependencies and layout properties.
  Native Apple hover/active projection and other form/document
  pseudo-classes are separate parity work; the shared Apple style projection
  has automated tests, but real UIKit/AppKit rendering remains unverified.

Imperative C++:

```cpp
button.setEnabled(false);
toggle.setChecked(true);
```

LBX:

```html
<Panel enabled={!disabled.get()}>
  <Button>Save</Button>
  <CheckBox bind:checked={remember}>Remember</CheckBox>
  <Label>Preferences</Label>
</Panel>
```

The column combinator, remaining generated pseudo-elements, nested native
rules and native at-rule evaluation remain staged work. Ordinary and
custom-property !important priority now works within the existing native
author cascade. See [CSS parity roadmap](../css/ParityRoadmap.md).

### Author declaration importance

Within Ladybyte's current single author origin and layer, an important
declaration wins over normal declarations before specificity and source
order are compared. An important inline declaration wins over important
stylesheet declarations; a normal inline declaration does not. Shorthands
compete with their supported longhands in the same order, including logical
properties mapped using the final direction. The inherited computed value
does not retain importance on a child.

    Button { padding: 8px !important; color: #116655 !important; }
    Button#save { padding-left: 32px; color: #810100; }
    Button#save.active { padding-inline-start: 13px !important; }

Here the normal ID rule cannot override the important padding/color.
The active important logical longhand can override the corresponding
important shorthand side. The same ordering applies to supported rich
inline declarations, generated captions, placeholder and marker colors,
and modal backdrop color. A winning invalid var() value still computes
to its inheritance/default rather than reviving a losing declaration.
Web uses CSSOM's native priority; native adapters retain the normal-rule
fast path. Multiple author layers, user/UA stylesheet origins and
remaining CSS-wide reset behavior are separate work. See
[MDN's importance reference](https://developer.mozilla.org/en-US/docs/Web/CSS/Reference/Values/important).

| Properties | Values |
| --- | --- |
| color-scheme | normal; light, dark, light dark or dark light; optional only, custom identifiers (unsupported schemes ignored) |
| color, background, background-color | #RGB, #RGBA, #RRGGBB, #RRGGBBAA, black, white, red, green, blue, transparent |
| width, height, min/max-width, min/max-height | Nonnegative absolute or font-relative lengths or percentages of a definite containing-block axis; auto/none as appropriate |
| gap | A single nonnegative length overriding panel spacing |
| padding, margin | One to four nonnegative lengths in CSS top, right, bottom, left order |
| font-size | Positive absolute or font-relative CSS length, or percentage of parent font |
| font-weight | normal or bold |
| font-style | normal or italic |
| direction | ltr or rtl; inherited by descendants |
| overflow | hidden, auto or scroll (auto/scroll enable both axes) |
| overflow-x, overflow-y | hidden, auto or scroll; enable each axis independently |
| scrollbar-width | auto, thin or none; controls automatic panel tracks without disabling scrolling |
| scrollbar-size | Ladybyte SDL extension: positive logical pixels (e.g. 16px), or auto to use the standard width default |

Absolute lengths in the shared CSS evaluator use logical reference pixels.
`in`, `cm`, `mm`, `Q`, `pt` and `pc` use the fixed CSS conversion
(1in = 96px), not device pixels. The same grammar applies to shared
ordinary dimensions, padding, margin, gap, font sizes, border and
outline lengths, including logical aliases. Font-relative lengths are also supported in the same shared length properties.
The cascade computes the winning font size before other lengths:

- `font-size: 1.25em` or `125%` refers to the parent font size.
- `font-size: 1.25rem` refers to the root's computed font size (on the root,
  it refers to the initial native root font size).
- `padding: 1em`, `gap: .5em`, widths, heights, constraints, margins and
  frame lengths use the element's final font size for `em` and the root
  font size for `rem`, even if `font-size` is declared later.
- Relative lengths work through scoped styles, custom variables, the
  ordered cascade, logical aliases, supported generated stack boxes and
  rich inline `font-size`. Inherited author font sizes are computed values,
  never a percentage or multiplier applied again at each descendant.

For deterministic sizes across native and browser targets, explicitly
set a root font size; otherwise platform-native baseline fonts can differ.
For instance:

```css
:root { font-size: 16px; }
.card {
  padding: 1em;
  gap: .5rem;
  width: 10rem;
  font-size: 125%;
}
.card > Label { font-size: 80%; }
```

With a 16px parent font the card font and padding are 20px, its gap is
8px, width is 160px and its label font is 16px. A change to the inherited
or root font recomputes these values. The native font-size subset still
requires a positive finite size; automatic accessibility font scaling
changes on real Apple devices require runtime verification.

### Percentage dimensions

Preferred, minimum and maximum width/height (including logical
`inline-size` and `block-size` aliases) also accept percentages of
the corresponding definite parent content-box axis:

```css
.parent { width: 240px; height: 160px; padding: 10px; }
.child { width: 50%; height: 50%; min-inline-size: 40%; }
```

The parent's inner size is 220 × 140 logical pixels, so the child's
preferred outer size is 110 × 70. Changing the parent's size recomputes
the child; values survive variables, cascade resets, and reparenting.
A finite measurement limit is not necessarily a definite size. When the
containing axis depends on its children, percentage preferred sizes act
like auto; unresolved percentage minimum and maximum sizes use zero and
no maximum respectively. Native stack layout supports fixed parent
sizes and known cross-axis stretch references; native viewport/root
and scrollbar content references follow the host. An intrinsic scroll
host's block size is not definite just because the viewport has a height.

### Percentage spacing

Nonnegative percentages in `padding` and `margin` (including physical
and logical edge shorthands and longhands) resolve against the containing
content-box inline size, including top and bottom edges. A single
percentage `gap` resolves against the panel's own definite content-box
main axis: width for horizontal stacks, height for vertical stacks.

```css
.parent { width: 240px; height: 160px; }
.child { padding: 5%; margin-inline: 2.5%; }
.parent { gap: 5%; }
```

With a 240px containing inline size, the child has 12px padding and
6px inline margins; the parent's gap is 8px vertically or 12px
horizontally if its content box is 240 × 160. Resizing, reparenting,
RTL logical edges, cascade resets and scrollbar gutters are reflected
at layout time. If the required reference is indefinite or cyclic,
percentage spacing resolves to zero in the current native stack layout.

This slice covers ordinary native box dimensions and spacing. Negative
and auto margins, two-axis gap, percentage/elliptical radius
interpolation and specialized flex/grid/table sizing remain
follow-ups. Actual Apple device layout and browser regression runtime
remain unverified. See [CSS Box Model](https://www.w3.org/TR/css-box-3/)
and [CSS Box Alignment](https://www.w3.org/TR/css-align-3/#gaps).
Font metric units and math functions are separate stages.
The custom SDL-only `scrollbar-size` extension remains unchanged.
See [CSS Box Sizing Level 3](https://www.w3.org/TR/css-sizing-3/)
and [CSS Values and Units](https://www.w3.org/TR/css-values-4/#lengths).

### Viewport-relative lengths

Use `vw` and `vh` for one percent of the viewport's width and height,
and `vmin`/`vmax` for the smaller/larger axis. In the current
horizontal writing mode, `vi` and `vb` use the inline width and block
height in both LTR and RTL. The viewport reference is the full logical
host window or scene, not its safe content region, a containing box,
or physical display pixels. Resizing and rotation recompute all supported
ordinary, generated-box and rich-font lengths, including `font-size`
and dependent `em`/`rem` values.

```css
.card { width: 50vw; height: 30vh; padding: 1vmin; gap: 1vmax; }
.card > Label { font-size: 2vi; }
```

For an 800 × 600 logical viewport, the card requests 400 × 180 pixels,
6px padding, 8px gap and a 16px label font. The actual layout still
respects the parent's limits. Standalone native elements without a
host reference cannot resolve viewport-dependent declarations yet.
All 18 small (`sv*`), large (`lv*`) and dynamic (`dv*`)
variants use their corresponding viewport snapshot. Classic `v*`
units use the large reference. The browser uses its true viewport
metrics. Current native window/scene hosts have no retracting browser
chrome, so their default snapshot uses the same full logical host bounds
for all three variants. Safe area and pixel ratio are independent.

A native host that genuinely supplies different viewport dimensions can
set the optional `ViewportMetrics::viewportVariants`, e.g.:

```cpp
ladybyte::ui::ViewportMetrics metrics{{800, 600}, {0, 20, 0, 10}, 2};
metrics.viewportVariants = ladybyte::ui::ViewportVariants{
  ladybyte::ui::Size{800, 500}, // small
  ladybyte::ui::Size{800, 700}, // large
  ladybyte::ui::Size{800, 600}  // dynamic
};
context.setViewportMetrics(metrics); // SDL host
```

Here, `10svh`, `10lvh` (or `10vh`), and `10dvh` resolve to
50px, 70px and 60px respectively. Updating a variant, even without
changing the main host size, recomputes affected styles. An explicit
snapshot with a missing variant leaves that reference unresolved.
No historical window extrema or safe-area deductions are invented.
Current UIKit/AppKit hosts publish fixed window bounds, and their actual
device runtime remains unverified; browser CSS handles dynamic chrome.
See [MDN length units](https://developer.mozilla.org/en-US/docs/Web/CSS/Reference/Values/length).

### Font metric lengths

In addition to `em` and `rem`, use `ch`, `ex`, `cap` and `ic`
for measurements relative to the selected font. Their root equivalents
are `rch`, `rex`, `rcap` and `ric`.

```css
.field { font-family: monospace; width: 20ch; padding: 1ex 1cap; }
.field > Label { font-size: 2ch; margin-left: 1ric; }
```

These refer to the unshaped advance of the zero glyph, x-height, cap-height,
and advance of the water ideograph, respectively. If the glyph is absent,
the native font map checks the actual fallback face. The CSS fallback uses
half an em for unavailable x-height/zero advance, one em for unavailable
ideographic advance, and the actual font ascent for an unavailable cap
height. A real zero advance remains zero. Current native writing mode is
horizontal.

The ordinary box, generated box and rich font-size cascades use the
same references. Font-size resolves local font-relative units against
the parent's computed font; a root font-affecting declaration refers
to the initial font. Other local lengths use the effective font on the
element itself. Font-family, size, weight, style and root changes
recompute the metric values without requiring a window resize.
SDL measures with its actual Pango font map; UIKit/AppKit source uses
native font selection and CoreText, and browser CSS uses browser metrics.
Actual Apple device and browser regression runtime remain unverified.
Line-height references are described below.
See [CSS Values and Units](https://drafts.csswg.org/css-values-4/#font-relative-lengths).

### Line height and line-relative lengths

```css
:root { font-size: 16px; line-height: 1.5; }
.notes { font-size: 20px; min-height: 3lh; gap: .5rlh; }
.notes > Label { line-height: 140%; }
```

A unitless `line-height` inherits as a factor of the element's own
font size. A length or percentage resolves to a logical length
before inheritance. `normal` uses the actual first available font's
natural line metrics. `lh` refers to the current computed line height,
and `rlh` to the root's. Font-size and line-height referring to their
own line-height use the parent or initial root metric. Zero remains
zero in computed geometry; an absent native normal metric is not
invented.

SDL's Pango renderer applies explicit line heights to actual text
lines, including multiline and inherited rich paragraph text.
The Apple source renderer applies paragraph heights to labels, while
mixed rich text and ruby may need larger line boxes. Native controls
may retain platform sizing; Cocoa's zero paragraph min/max denotes
unrestricted line height.

Rich inline spans also accept `line-height` through retained CSS and
literal LBX styles. A nested inline font uses its parent's computed
line height for `font-size: 1lh`, and `rlh` continues to refer to the
root. For example:

```xml
<P>Regular <Span style="line-height:2;font-size:20px"><Span style="font-size:1lh">Tall</Span></Span><Br/>Next line</P>
```

SDL applies the computed inline heights to Pango attributed runs,
with a paragraph-height floor and ruby extents preserved. This is
not yet the exact CSS baseline-strut algorithm for heterogeneous
faces, empty inline boxes, or nested inline boxes without their own
glyphs. UIKit/AppKit compute and retain the same inline values
(including `lh`), but native rendering currently uses the paragraph's
line height rather than individual inline heights. The exact native
rich line-box and control projection is tracked in 03D3C2B / Stage 04.
The browser evaluates its own CSS. Actual Apple device/browser runtime
remains unverified.

### Typed CSS math (Stage 03E1)

Use `calc()`, `min()`, `max()` and `clamp()` for shared numeric
and length values where the reference is known at computed-value time.

```css
:root { font-size: 16px; }
.card {
  font-size: calc(100% + 2px);
  line-height: calc(1.25 * 2);
  width: clamp(100px, 40vw, 320px);
  padding: calc(.5em + 2px) min(1rem, 12px);
  border-radius: calc(12px / 2) / 4px;
}
.card > Button { width: calc(50% / 2); }
```

Calculations use CSS token grammar and normal operator precedence.
Spaces are required around binary `+` and `-`. Numbers can multiply
lengths or percentages; division by a nonzero number or compatible
dimension is supported.
Functions may nest, with bounded depth and argument counts. Source
variables and environment values are substituted before evaluation.
Nonnegative length properties clamp a negative mathematical result
to zero; outline offsets retain signed lengths. Native fonts still
require a positive size. Unitless line-height calculations retain the
number as an inheritable factor. Pure percentage math retains the
percentage for normal native layout. Font-size and line-height can
mix percentages with lengths because their font basis is known.

### Layout-dependent size calculations (Stage 03E2A)

Ordinary and generated width, height, min/max sizes and their logical
equivalents also retain mixed length-percentage expressions until layout
has an independently definite containing-block dimension.

```css
.card { width: calc(100% - 24px); }
.card > Label {
  inline-size: clamp(80px, calc(50% + 1em), 240px);
  block-size: calc(50% - 8px);
}
.card::before { content: ''; width: calc(100% - 12px); height: 8px; }
```

The calculated font and viewport lengths are captured in the computed style;
only the percentage reference remains deferred. Nested comparisons
are evaluated against the current content box, not sampled or linearized.
An indefinite reference preserves the ordinary automatic size/min/max
fallback, while a definite zero is evaluated as zero. Negative calculated
sizes clamp to zero at layout time. Replacing a calculation with a literal,
CSS-wide resets and layer rollback clear or restore the deferred value.

### Layout-dependent spacing (Stage 03E2B)

Mixed calculations now also work in ordinary and generated padding,
ordinary margins, and the supported stack gap property, including
logical edges and shorthands.

```css
:root { padding: calc(3% + 4px); }
.card {
  padding: calc(5% + 2px) min(10%, 20px);
  margin-inline: calc(2% + .5em);
  gap: calc(5% + 4px);
}
.card::before { content: ''; padding: calc(10% + 3px); }
```

All padding and margin edges use the containing block's inline width,
including vertical edges. Stack gaps use independently definite
content width in horizontal stacks or content height in vertical stacks.
The same retained calculation is evaluated during measurement and
arrangement, including after resize, font changes and RTL remapping.
When a layout axis is indefinite, the current native cyclic spacing
contract uses a zero contribution until a real basis is known; it does
not substitute a made-up size or claim complete CSS intrinsic sizing.
A definite zero is evaluated as a real zero basis and the fixed term
is preserved. The current native nonnegative spacing contract clamps
negative calculated values; signed margins and full independent
row/column gap layout are separate future work.

### Layout-dependent elliptical corner calculations (Stage 03E2C)

Mixed length-percentage calculations also work in ordinary and generated
corner radii, including the logical corner longhands and elliptical
shorthand.

```css
.card {
  border-radius: calc(50% - 4px);
}
.badge {
  border-radius: calc(25% + 2px) / min(50%, calc(10% + 3px));
  border-start-start-radius: calc(40% + 1em) 0px;
}
```

The horizontal radius resolves against the used border-box width and the
vertical radius against its height. A single relative radius expression
resolves independently on both axes. If corner arcs would overlap, all
corners shrink proportionally according to the final border-box geometry.
An explicit zero on either axis leaves the corner square. Computed
font-relative parts and deferred percentage parts remain separate;
the same geometry resolver is used by SDL and Apple shape-layer paint.
Clipping, hit-geometry and interpolation parity remain separate work.

Stage 03E2's retained size, spacing and radius calculations are implemented
for the existing native layout model. Remaining dimensional arithmetic, nonfinite math keywords, trigonometric and advanced math functions are tracked in 03E3. Actual Apple device and
browser runtime remain unverified.

### Finite stepped and sign math (Stage 03E3A)

The same shared calculation parser supports `abs()`, `sign()`,
`hypot()`, `round()`, `mod()` and `rem()` with finite arguments.

```css
.card {
  width: round(up, calc(50% + 10px), 20px);
  height: hypot(60px, 80px);
  padding: mod(calc(10% + 3px), 10px);
  border-radius: abs(calc(20% - 25px));
  line-height: round(1.7);
}
```

`abs()` preserves its input type; `sign()` returns a scalar.
`hypot()`, `round()`, `mod()`, and `rem()` require compatible
argument types. Rounding accepts nearest (default, ties toward positive
infinity), up, down and to-zero. Number-valued rounding defaults to a
step of one; lengths and percentages require a compatible explicit step.
A negative step is equivalent to its magnitude. Modulus uses the
divisor's sign, whereas remainder uses the dividend's sign.
Zero divisors/steps and nonfinite intermediate results are rejected under
the current finite math contract. Mixed percentage calculations retain
their actual basis through nonlinear operations and through a deferred
scalar such as `sign()`; a definite zero basis is not a fabricated
nonzero step. The same operations are used for constant and deferred
evaluation.

### Finite constants and exponential math (Stage 03E3B)

Number-valued calculations accept case-insensitive `pi` and `e` inside
math functions, plus `pow(A,B)`, `sqrt(A)`, `log(A[,B])` and `exp(A)`.
All operands must resolve to numbers; a scalar can multiply a length or a
percentage, including a scalar retained until its percentage basis is known.

```css
.card {
  font-size: calc(1rem * pow(1.25, 2));
  width: calc(40px * pow(2, sign(50% - 200px)));
  height: calc(25px * sqrt(16));
  line-height: log(8, 2);
  padding: calc(1px * exp(log(4)));
}
```

The optional logarithm base defaults to e. Negative square roots,
nonpositive logarithm arguments, bases that are nonpositive or equal
to one, and nonfinite results are invalid in the current finite subset.
### Finite trigonometric calculations (Stage 03E3C)

The calculation evaluator supports `deg`, `grad`, `rad` and `turn` as
angle dimensions, stored in radians internally. `sin()`, `cos()` and
`tan()` take an angle or a radian-valued number and return a number.
`asin()`, `acos()` and `atan()` take a number and return an angle.
`atan2(y,x)` takes compatible numeric quantities, including lengths and
percentages resolved against the property's actual reference.

```css
.card {
  width: calc(100px * cos(atan2(50% - 100px, 100px)));
  height: calc(80px * sin(.25turn));
  font-size: calc(1rem * (1 + sin(30deg)));
  line-height: calc(1 + cos(60deg));
}
```

Nested angle computations preserve type; a bare angle cannot substitute
for a length or scalar. Finite angle arithmetic has the same compatible
comparison and scalar-product rules as lengths. Inverse sine and cosine
reject arguments outside [-1, 1]; tangent at asymptotes is
implementation-dependent. Percentage-based operations retain their basis,
including zero. Angle-valued properties (e.g. transform), general
dimensional type algebra and nonfinite semantics are separate follow-ups.
Actual Apple device/browser runtime remains unverified.

### Finite dimensional ratios (Stage 03E3D1)

Like dimensions divide to a unitless number. The same CSS may combine
absolute, font-relative and viewport-relative lengths or angles in
different units, then multiply the quotient by a length. Mixed
length-percentage ratios and ratios of percentages in length-relative
properties use the actual containing reference, retained until layout
if necessary.

```css
.card {
  width: calc(10px * ((50% + 10px) / 10px));
  height: calc(40px * (.5turn / 90deg));
  font-size: calc(1rem * (100vw / 400px));
  line-height: calc(24px / 16px);
}
```

A quotient is a number, not a length. Incompatible dimensions and zero
divisors (including a zero resolved percentage divisor) are invalid
under the finite calculation contract.

### Compound dimensional products and inverses (Stage 03E3D2)

Intermediate products and inverses can carry signed integer powers of the
supported length and angle dimensions. Multiplication adds powers;
division subtracts them. The finished calculation must simplify to a
supported single dimension, percentage or number. Intermediate
addition, comparison and other type-preserving functions require
identical dimension powers.

```css
.card {
  width: calc((50% * 10px + 10px * 10px) / 10px);
  height: calc(10px * 20px / 5px);
  font-size: calc(2rem * 10px / 20px);
  line-height: calc((24px * 1rad) / (16px * 1rad));
}
```

Pure percentages in scalar-only products retain their ordinary form;
compound math converts them using the actual property reference, deferring
until layout where necessary. Uncancelled compound results, mismatched
sums and zero divisors are rejected. Fractional dimension powers in
draft exponential functions, other dimension kinds, nonfinite CSS
results and angle-valued properties remain separate follow-ups. Actual
Apple device/browser runtime remains unverified.

### Optional clamp bounds (Stage 03E3D3A)

Either outer bound of `clamp()` may be `none`. An omitted lower bound
means only the upper limit applies; an omitted upper bound means only
the lower limit applies. Omitting both evaluates the center unchanged.

```css
.card {
  width: clamp(none, 50% + 10px, 320px);
  height: clamp(80px, 50%, none);
  font-size: clamp(1rem, 4vw, none);
  line-height: clamp(none, 2, 1.5);
}
```

The center always requires a valid typed calculation. The remaining
bounds must be compatible with it; the lower wins if the bounds
conflict. Percentages retain their actual reference and no numerical
infinity is substituted for an omitted bound. Nonfinite numeric
keywords and range resolution are separate follow-ups. Actual Apple
device/browser runtime remains unverified.

### Nonfinite intermediate values (Stage 03E3D3B)

The CSS calculation evaluator recognizes `infinity`, `-infinity` and
`NaN` within math functions. Special values propagate through typed
arithmetic, comparisons, rounding and other supported operations.
NaN is infectious and signed zero is preserved inside calculations.
A later operation can reduce an infinite intermediate value to a
finite result, including in a retained expression.

```css
.card {
  width: calc(20px * min(5, 10px / (50% - 50px)));
  height: min(80px, 1px / 0);
  font-size: min(2rem, infinity * 1px);
  line-height: max(1.5, -infinity);
}
```

### Final NaN and signed-zero normalization (Stage 03E3D3C1)

Authored zero literals, including negative zero, are unsigned CSS zero.
Operations can generate signed zero internally, and nested math keeps
that sign until the outer calculation is complete. A final NaN or signed
zero is normalized to positive zero of the calculation's existing type,
also when percentages are resolved at layout time. A scalar is still
not a length; malformed and dimensionally incompatible values remain
invalid.

### Geometry ranges (Stage 03E3D3C2A)

Ladybyte's native CSS geometry supports logical coordinates in the
implementation-defined range of ±262,144 pixels (2^18), leaving
headroom below Pango's 32-bit fixed-point limits and preserving
subpixel float precision. Nonnegative dimensions, spacing, borders
and radii clamp to [0, 262,144]; signed outline offsets clamp to
[-262,144, 262,144]. This applies at the final used-value boundary,
including oversized finite results and retained percentage math, not
during intermediate arithmetic. Explicit `max-width: none` remains an
unbounded constraint, never an infinite actual widget size.

```css
.card {
  width: calc(infinity * 1px);
  max-width: 120px;
  height: calc(-infinity * 1px);
}
```

### Typography ranges (Stage 03E3D3C2B)

Native CSS-authored positive font sizes are capped at 1,024 logical pixels
to keep glyph rasterization and native control fonts bounded. The shared
ordinary and rich text cascade limits absolute line-height to 262,144
logical pixels and unitless multipliers to [0, 256]. The multiplier remains
unitless through inheritance, so its product with a CSS-sized font remains
within the geometry range. Percentages use the actual relevant parent or
element font size before clamping. The range is applied only to the final
typed value: intermediate infinity can still recover to a moderate size.

```css
.title {
  font-size: min(2rem, infinity * 1px);
  line-height: min(1.5, infinity);
}
```

Negative literal font sizes and line heights remain invalid. Calculated
negative and NaN line heights become zero. These numerical ceilings are
implementation-defined; Web uses the browser's own ceilings.

### Zero font sizes (Stage 03E3D3C2C1)

SDL and the shared CSS cascade accept a genuine zero font size, including
`font-size: 0`, `calc(NaN * 1px)` and `calc(-infinity * 1px)`.
Font-relative metrics and inherited percentages of zero remain zero;
a descendant can recover with a positive absolute or root-relative size.
Pango retains logical text positions but emits no glyph or decoration
draw commands for zero-size runs. An explicit line-height still allocates
vertical space, and the widget's background and border are independent.
Rich text retains an absolute size when a scale cannot represent a
positive descendant of a zero-size paragraph.

### Plain Apple labels and push buttons (Stage 03E3D3C2C2A)

[AppKit's native font constructor](https://developer.apple.com/documentation/appkit/nsfont/init(name:size:)) interprets size zero as its default
font size. The plain label projection therefore retains the authored
string and the platform view while suppressing glyph drawing and
providing a zero-width intrinsic text size. Absolute line-height still
reserves one line box per authored line, and the surface continues to
own its CSS padding and decoration. Positive-size updates restore
ordinary native measurement and drawing. The native push button keeps
its chrome, action and accessibility name while its visual title is
empty at zero size. In the generated FeatureLab, toggle the zero-size
caption/action section: the two-line tinted label retains its two
20-pixel line boxes and padding, the button can restore the positive
font size even when its visual title is empty, and the next toggle
shows the normal caption again.

The projection's plain-text dimensions are tested against the actual SDL
text engine and both portable Apple suites. UIKit/AppKit source changes
have not been compiled or run with Xcode in this environment. Native
rich text and other controls (including editable fields, pickers,
toggle captions and list markers), exact button line-height and
accessibility/runtime verification remain follow-ups.

### Apple rich font size recovery (Stage 03E3D3C2C2B1)

Rich run sizes now use the logical paragraph size and the absolute
override when present, rather than a nonzero backing native font.
Positive absolute descendants recover when a paragraph has zero size;
unmarked text and generated runs inherit true computed zero. The
uniform all-zero rich paragraph without links or ruby uses the same
zero-extent native caption projection, including its explicit line
boxes. The original attributed string is retained. For mixed runs, the source requests a clear foreground, removes
text decorations, and excludes zero-size runs from generated inline
pointer/focus geometry. Actual color-glyph painting and native hit
behavior remain unverified. The backing string still needs
native zero-advance projection for mixed runs; its tiny nonpainting
font can consume space. Apple recommends [run delegates on object replacement characters](https://developer.apple.com/documentation/coretext/kctrundelegateattributename) rather than arbitrary complex text; a correct mapped mixed-run projection must retain bidi and UTF-16 ownership. This limitation, heterogeneous line heights,
ruby, links, editors and other controls require an actual Apple SDK
and device for further verification. FeatureLab includes both uniform
zero rich text and positive descendant recovery.

Shared sizing is tested against SDL and the Apple portable evaluator;
the UIKit/AppKit source has not been compiled or run with Xcode.
This is not a claim of complete Apple zero-size font parity.

### Named CSS colors (Stage 03F1)

The shared native evaluator accepts all 148 opaque named sRGB colors in
[CSS Color 4](https://www.w3.org/TR/css-color-4/#named-colors),
including `rebeccapurple`, `aliceblue`, `darkslategrey` and the standard
gray/grey, aqua/cyan and fuchsia/magenta aliases. Names are ASCII
case-insensitive, and CSS escapes are decoded as tokens. The special
`transparent` keyword has zero alpha. Hexadecimal 3-, 4-, 6- and
8-digit forms retain exact byte channels and accept valid hash escapes.

```css
.card {
  --ink: ReBeccAPurple;
  color: var(--ink);
  background-color: AliceBlue;
  border: 2px solid DarkSlateGrey;
}
.card::before { content: "Note"; color: GoldenRod; }
```

These literal colors flow through ordinary and rich text, generated
content, markers, placeholders, backdrops and border/outline styles.
Existing border/outline `currentcolor` behavior also accepts escaped
keyword spelling; broader contextual color and system colors, RGB/HSL
functions, modern color spaces and interpolation remain separate stages.

### Contextual foreground and background (Stage 03F2A1)

Ordinary widgets accept `color: currentColor` and
`background-color: currentColor` (including the color-only `background`
shorthand). For the foreground, the keyword uses the inherited foreground,
or the theme's foreground at the root. For the background, the keyword
uses the widget's final foreground after cascade, regardless of the order
of the declarations. Explicitly inheriting a symbolic background retains
the keyword so it uses the child's own foreground.

```css
.card { background-color: currentColor; color: teal; }
.card.active { color: tomato; }
.card Label { color: white; }
```

The SDL painter also follows the animated foreground for a symbolic
background. Apple portable computation resolves the actual host or selected
theme color; native bridge execution still needs Xcode/device verification.

### Rich inline contextual colors (Stage 03F2A2A)

Rich text uses the paragraph's actual foreground when an inline background
refers to `currentColor`. Unstyled runs continue to use the native paragraph
color without an explicit paint override. A nested inline color change
does not recolor the background behind it; an explicit
`background-color: inherit` of a parent's symbolic background uses the
child's own foreground instead.

```html
<P css="color:teal">
  <Span style="background-color:currentColor">
    <Span style="color:white">White on teal</Span>
    <Span style="color:tomato;background-color:inherit">
      <Span style="color:white">White on tomato</Span>
    </Span>
  </Span>
</P>
```

The example uses the same LBX on native and Web. Native inline paint
is flattened into glyph runs; full layered background compositing remains
separate. System colors and functional colors are tracked separately.

Browser CSS handles its own rendering; actual Apple device/browser
runtime is not verified by portable tests.

### Generated and pseudo-element contextual colors (Stage 03F2A2B)

Generated text and boxes, list markers and placeholders accept
`color:currentColor` using their originating widget’s foreground.
Explicit `color:initial` selects the native/theme initial foreground,
not the widget’s authored color. On generated boxes and dialog
backdrops, `background-color:currentColor` resolves after the pseudo’s
own color cascade; explicit inheritance of a symbolic background uses
the pseudo’s own final foreground.

```css
Panel.card { color:teal; background-color:currentColor; }
Panel.card::before { content:""; background-color:inherit; color:orchid; width:24px; height:8px; }
Dialog { --scrim:#12345680; }
Dialog:modal::backdrop { background-color:currentColor; color:var(--scrim); }
```

The backdrop inherits custom properties from the originating dialog,
while author rollback restores the native scrim and initial or invalid
computed background values are transparent. Native SDL paint and shared
Apple contracts are tested; real UIKit/AppKit and browser rendering
remain to be verified on those runtimes.

### System colors (Stage 03F2B)

All 19 [CSS Color 4 system colors](https://www.w3.org/TR/css-color-4/#css-system-colors)
and the 23 specified deprecated aliases are supported in the implemented
color declarations. For example:

```css
Panel.card {
  color-scheme: light dark;
  color: CanvasText;
  background: Canvas;
  border: 1px solid ButtonBorder;
}
Button.primary { background-color: AccentColor; color: AccentColorText; }
TextInput::placeholder { color: GrayText; }
```

These are semantic color roles, resolved at computation time using the
element's final color scheme, so a descendant explicitly inheriting a
system color receives the originating element's computed color even if
the descendant has a different scheme. `currentColor` remains a separate
contextual value. They also work inside the supported border/outline
shorthands, rich inline runs, generated boxes, markers, placeholders and
dialog backdrops.

SDL uses its existing widget theme as its UA palette, including custom
tokens and supported light/dark variants. The legacy SDL theme has no
OS palette or alternate colors; the closest related focus/pressed/hover
roles stand in for links, accent, selections and marks. UIKit and AppKit
use native semantic colors resolved with the view's traits or appearance;
UIKit approximates selected text/items with the current tint, and Mark
with system yellow. AppKit uses selected text/control colors and the
native find highlight. Where a role has no paired native foreground,
contrast is derived from the background. All link roles deliberately
avoid history-dependent coloring. A selected token theme uses its own
semantic roles and supported variants, rather than a hardcoded external
palette. Web retains the browser's system colors, which may have different
RGB values. The `accent-color` property, forced-colors mode and OS
palette integration beyond SDL's existing theme are separate work.
Actual UIKit/AppKit and browser rendering, including live OS-only accent
and appearance-change notifications, are not verified by the portable tests.

### RGB and HSL functions (Stage 03F3)

The shared native color evaluator accepts the [CSS Color 4 RGB and HSL
functions](https://www.w3.org/TR/css-color-4/#rgb-functions), including
both spellings of each function, comma-separated legacy values and
modern space-separated channels with optional slash alpha.

```css
Panel.card {
  color: rgb(30 20% 100 / 80%);
  background: rgba(50%, 20%, 0%, 20%);
  border: 2px solid hsl(120 100% 35%);
}
Panel.card::before { content: ""; background-color: hsl(.5turn 100 50 / 50%); }
```

Legacy RGB requires all three channels to be numbers or all three to
be percentages; modern RGB permits mixed types. Legacy HSL requires
percentage saturation/lightness, while modern HSL also permits numbers
on the 0–100 reference scale. Hue can be a number in degrees or an angle
in deg, grad, rad or turn. Both modern syntaxes allow missing channels
with `none`; omitted alpha is opaque. RGB and alpha clamp to their
supported range and negative HSL saturation clamps to zero.

Channels use the same typed math evaluator as the other CSS values.
Color percentages remain independent from length percentages, with
typed arithmetic, nonfinite results, percentage reference scales and
final font/viewport context. For example, the following red channel
changes when the widget font size changes:

```css
Panel.card {
  color: rgb(calc(100 + 1em / 1px) 20 30);
  font-size: 24px;
}
```

The parser retains canonical floating-point channels and missingness
in its intermediate typed color. The existing native style/painter then
projects to byte sRGB using the gamut mapper described below. HSL
values outside the sRGB gamut retain their extended conversion before
actual-value mapping. Retaining full precision/missingness through
the cascade and interpolation is tracked in 03F5. Web delegates to actual browser CSS; native SDL paint and
Apple portable contracts are tested, but actual Apple and browser
runtime verification remains pending.

### HWB functions (Stage 03F4A)

The [CSS Color 4 HWB notation](https://www.w3.org/TR/css-color-4/#the-hwb-notation)
uses hue, whiteness and blackness. Numbers and percentages share the
0–100 reference scale for whiteness and blackness; hue accepts angles,
and the optional slash introduces alpha. Legacy commas are invalid.

```css
Panel.card {
  color: hwb(150 20% 10%);
  background-color: hwb(.5turn 25% 35% / 80%);
  border: 2px solid hwb(45 40% 80%);
}
```

Whiteness and blackness are retained without individual clamping.
When their sum reaches 100%, their ratio determines an achromatic gray,
independent of hue. Missing channels and typed math use the same path
as RGB/HSL. Conversion now exposes floating-point encoded sRGB before
the byte paint boundary. Out-of-gamut colors use the shared perceptual
mapper (03F4D).
Web delegates to browser CSS.

### Lab, LCH, OKLab and OKLCh (Stage 03F4B)

The [CSS Color 4 perceptual color functions](https://www.w3.org/TR/css-color-4/#lab-colors)
use a lightness axis with two signed Cartesian coordinates (Lab/OKLab)
or a nonnegative chroma and hue angle (LCH/OKLCh).

```css
Panel.card {
  color: lab(44.35772% 36.0479 -58.9859);
  background-color: oklch(85% 0.04 70deg / 50%);
  border: 2px solid lch(50 25 90deg);
}
Label.caption { color: oklab(50% 0 0); }
```

| Space | Lightness 100% | Cartesian ±100% or chroma 100% |
| --- | ---: | ---: |
| Lab | 100 | ±125 |
| LCH | 100 | 150 |
| OKLab | 1 | ±0.4 |
| OKLCh | 1 | 0.4 |

Numbers use their native coordinate scale; hue takes the same angle syntax
as HSL. Lightness is clamped to its defined range, and negative polar
chroma to zero. Signed Cartesian coordinates and positive chroma beyond
the reference range remain valid. Modern space-separated syntax supports
`none`, typed channel calculations, and optional slash alpha.

Native conversion evaluates Lab in its D50 white point, adapts it to D65,
and converts to encoded sRGB. OKLab uses D65 directly. The shared
floating-point conversion preserves out-of-gamut channels until the byte
paint boundary. Pure black and white lightness endpoints are displayed
as such, while the typed coordinates remain available for future
interpolation. Out-of-gamut paint uses the shared perceptual gamut
mapper (03F4D); the browser uses its native CSS color system.
Ordinary foreground/background (03F5B1), frame/placeholder colors
(03F5B2A) and rich inline colors (03F5B2B) retain exact channels and
missingness; generated, marker and backdrop colors preserve the same
precision (03F5B2C). Contextual color consumers and interpolation remain
03F5.

### Explicit color spaces (Stage 03F4C)

The [CSS Color 4 color() function](https://www.w3.org/TR/css-color-4/#color-function)
accepts an explicit predefined space and three number, percentage, or
`none` coordinates, followed by optional slash alpha. The available
identifiers are:

- `srgb`, `srgb-linear`
- `display-p3`, `display-p3-linear`
- `a98-rgb`, `prophoto-rgb`, `rec2020`
- `xyz` (D65 alias), `xyz-d65`, `xyz-d50`

```css
Panel.card {
  color: color(display-p3 0.43 0.5 0.38);
  background-color: color(srgb-linear 70% 80% 60% / 50%);
  border: 2px solid color(xyz-d50 0.2004941 0.140872 0.4470838);
}
```

All ten identifiers use 0–1 as the percentage reference range. Negative
coordinates and coordinates above 1 remain valid and are preserved in
the typed representation; unlike `rgb()`, explicit `color(srgb ...)`
does not clamp its authored channels. Typed channel math, missing
components and alpha share the previous parser. Custom profiles remain follow-up work; relative color notation is described below.

Native conversion decodes each RGB transfer curve and converts its
primaries to XYZ, adapting ProPhoto or XYZ D50 into D65 before encoded
sRGB. Display P3 uses the same nonlinear transfer curve as sRGB; A98
uses the 563/256 exponent, ProPhoto uses its linear toe and 1.8
exponent, and current CSS Color 4 specifies display-referred BT.1886
gamma 2.4 for Rec.2020. Linear-light spaces skip source decoding.

The floating-point conversion retains ordinary out-of-gamut channels;
perceptual gamut mapping occurs at the native paint boundary.
Ordinary foreground/background retain exact color space, channel values
and missingness in native style storage alongside the byte sRGB paint
result (03F5B1). Frame borders, outlines and placeholder colors retain
the same computed color representation (03F5B2A) through logical and
physical shorthands, inheritance, layer rollback, resets, and the final
foreground for symbolic `currentColor`. Native theme roles are resolved at
the originating element, and paint remains byte sRGB. Rich inline
foreground/background (03F5B2B) preserve those channels through nested
runs, scoped variables, layers, semantic defaults and inherited or local
color schemes. The resolver keeps the author's computed background
separately from flattened glyph paint, so explicit inheritance and
symbolic `currentColor` retain the correct color even when visible bytes
match. Generated content, markers and dialog backdrops retain exact
foreground/background colors (03F5B2C), including inherited originating
colors, cascade layer resets and symbolic `currentColor`. Their native
paint and UA fallback behavior are unchanged. Contextual color consumer integration and interpolation are described below. The native
color grammar now uses a common typed operand (03F5B3A): absolute
colors retain their space/channels, while `currentColor` and system roles
retain their semantic identity until the caller supplies the appropriate
foreground or host palette. Color-form `light-dark()` selects a typed
operand after scheme selection. Both absolute and deferred contextual
color mixes and relative syntax are described below. Web delegates to the browser's supported CSS color spaces.

### Absolute color mixing (Stage 03F5C1)

```css
:root {
  --primary: #6750a4;
  --surface: color-mix(in oklab, var(--primary) 12%, white);
}
Panel {
  background-color: var(--surface);
  color: color-mix(in srgb, #810100 30%, #1b1717);
  border: 1px solid color-mix(in srgb-linear, red, blue);
}
```

All predefined rectangular and polar CSS color spaces are supported
for absolute `color-mix()`. Mixing uses exact floating channels rather
than byte sRGB: referenced spaces are converted without gamut clipping,
analogous individual and grouped missing components are carried forward,
powerless converted hue is treated as missing, and alpha is premultiplied
and unpremultiplied according to CSS Color 4. Polar mixing supports
`shorter hue`, `longer hue`, `increasing hue` and `decreasing hue`.

The modern CSS Color 5 working draft supports omitted weights,
percentage normalization, one or more colors, default Oklab and
variadic order-dependent polar mixing. Ladybyte implements that absolute
syntax; a sum below 100% reduces final alpha, and an all-zero sum is
transparent according to the current draft. Variables, percentage math,
nested absolute mixes and color-form `light-dark()` participate in the
shared native cascade. Native paint continues to use perceptually mapped
byte sRGB. Browser implementations may lag the newer draft syntax. A comparison
with literal absolute examples from the
[Web Platform Tests computed color-mix cases](https://github.com/web-platform-tests/wpt/blob/master/css/css-color/parsing/color-computed-color-mix-function.html)
matched 445 of 446 selected reference pairs within a 0.002 encoded-sRGB
and alpha tolerance, with no mismatches among evaluable examples; the
one skipped case uses the as-yet unsupported `sibling-index()` function.
This is a numerical reference check, not a browser conformance run.

### Contextual color mixing (Stage 03F5C2)

```css
Panel {
  color: color-mix(in srgb, currentColor, blue);
  background-color: color-mix(in srgb, currentColor 20%, white);
  border-color: color-mix(in srgb, CanvasText, currentColor);
}
```

Nested `currentColor` and system-color operands are retained as typed
expressions until the correct context is known. In a `color` declaration,
`currentColor` uses the resolved inherited foreground (or the root native
default); in a background, frame or presentation declaration it uses
the element's final foreground, independent of declaration order. An
explicitly inherited background mix still resolves its symbolic
`currentColor` against the descendant's foreground. System roles are
fixed at the originating element and survive inheritance without
switching to a descendant palette. Rich inline content, placeholders,
generated boxes, markers and backdrops use the same expression evaluator.
See the
[CSS Color 5 mixing specification](https://www.w3.org/TR/css-color-5/#color-mix)
and [CSS Color 4 interpolation](https://www.w3.org/TR/css-color-4/#interpolation).

### Relative colors (Stage 03F5D)

Use an existing color as the origin of a new color, including a CSS
variable, `currentColor`, a system role, or a nested color expression.

```css
Panel.card {
  --accent: oklch(55% .15 30);
  color: var(--accent);
  background-color: rgb(from currentColor r g b / 15%);
  border-color: oklch(from var(--accent) calc(l + .1) c h);
  outline-color: color(from currentColor display-p3 r g b / 60%);
}
```

The shared native evaluator implements modern relative `rgb()`, `rgba()`,
`hsl()`, `hsla()`, `hwb()`, `lab()`, `lch()`, `oklab()`, `oklch()`
and `color()` with all ten predefined RGB/XYZ identifiers. The origin is
converted to the processing space before channel references are evaluated.
Each channel keyword is a number in the function's scale (for example,
RGB uses 0–255, HSL saturation uses 0–100, and `color(srgb ...)` uses
0–1). Channel calculations use the typed CSS math evaluator, not textual
substitution. Hue references are degrees; alpha uses 0–1 and defaults to
the origin's alpha if omitted. A missing direct reference remains missing,
whereas numeric math on that channel uses zero. Analogous missing channels
are carried across color spaces. Extended RGB, XYZ and opponent-axis
coordinates survive until gamut mapping; the perceptual lightness/chroma
domains and alpha follow computed-color range rules.

The December 2026 Color 5 working draft also defines `alpha(from color / value)`,
which changes only the alpha channel and preserves the origin color space.
Native supports this draft function, but browser support is version-dependent;
use an ordinary fallback declaration where that matters.

```css
Panel {
  background-color: rgba(129, 1, 0, .15);
  background-color: alpha(from currentColor / 15%);
}
```

Contextual relative colors follow the same origin/system palette and final
foreground resolution as deferred color mixing above. They can be nested
inside `color-mix()`, `light-dark()`, and other relative functions. Native
backgrounds, frames, rich text, generated content, markers, placeholders and
backdrops use the shared evaluator, and explicitly inherited contextual
expressions retain their symbolic origin.

Independent numerical/grammar checks against the Web Platform Tests relative
and alpha reference files matched 1,219 computed reference cases using the
fixture's numeric tolerances and rejected all 184 selected invalid cases.
One unsupported `sibling-index()` example was skipped. These are native
reference checks, not a browser conformance run. Actual browser and Apple
device runtime remain pending. See [CSS Color 5 relative
colors](https://www.w3.org/TR/css-color-5/#relative-colors).

### Automatic contrasting colors (Stage 03F5E1)

Use `contrast-color()` to choose opaque black or white for a solid color:

```css
Panel.card {
  --surface: light-dark(#eee7d9, #241f2a);
  background-color: var(--surface);
  color: contrast-color(var(--surface));
}
```

CSS Color 5 leaves the contrast metric to the user agent. Ladybyte
compares relative luminance against black and white using the actual
gamut-mapped native sRGB paint, picks the higher contrast ratio, and
prefers white at a tie. Nested colors, relative colors, system roles
and `currentColor` are supported; deferred origin colors use the same
cascade rules as other contextual color expressions. The function treats
the supplied color as a solid swatch, independently of its alpha. It
does not inspect the actual composited background, and does not guarantee
legibility for small text or images. Web delegates to the browser's
own contrast algorithm, which can choose differently near the threshold.

The native test lattice covered 4,352 opaque RGB and grayscale samples,
including the transition between adjacent grays, and checked a contrast
ratio of at least 4.5:1 for the chosen endpoint. All 17 selected WPT computed
reference values resolved to an allowed opaque black/white result, all 17
valid values parsed and all 9 invalid cases were rejected. These checks are
not a browser conformance run. See [CSS Color 5 contrast-color()](https://www.w3.org/TR/css-color-5/#contrast-color)
and [MDN contrast-color()](https://developer.mozilla.org/en-US/docs/Web/CSS/Reference/Values/color_value/contrast-color).

### Uncalibrated device CMYK (Stage 03F5E2)

Ladybyte accepts the modern CSS Color 5 `device-cmyk()` syntax and
its historical four-number comma-separated form. Modern components
accept numbers or percentages, missing values, typed math and an
optional slash alpha. The native implementation clamps ink channels
and alpha to their valid ranges and projects uncalibrated ink values
to floating sRGB with the standard naive CMYK-to-RGB approximation.
Nested color functions and CSS variables work as with other absolute colors.

```css
Panel.card {
  background-color: rgb(178 34 34);
  background-color: device-cmyk(0 81% 81% 30%);
  color: contrast-color(device-cmyk(0 81% 81% 30%));
}
```

This is a display approximation, not calibrated print color. It does
not load ICC profiles or preserve printer device values for printing;
`@color-profile` and calibrated CMYK remain separate work. Browser support
for this draft function varies, so retain an ordinary color fallback
for Web. See [CSS Color 5 uncalibrated CMYK](https://www.w3.org/TR/css-color-5/#device-cmyk)
and [MDN device-cmyk()](https://developer.mozilla.org/en-US/docs/Web/CSS/Reference/Values/color_value/device-cmyk).

### Native perceptual gamut mapping (Stage 03F4D)

The native sRGB paint path uses [CSS Color 4 binary search with local
MINDE](https://www.w3.org/TR/css-color-4/#css-gamut-mapping), one of the
standard permitted mapping methods. It preserves colors already within
sRGB exactly and reduces chroma along a constant OKLCh lightness/hue
direction for out-of-gamut colors. A local clip is accepted only when
its OKLab color difference is below the 0.02 just-noticeable threshold;
the search converges to a chroma tolerance of 0.0001. Black and white
lightness endpoints and numerical endpoint noise are handled explicitly.

```css
Panel.card {
  color: oklch(80% 0.35 30);
  background-color: color(display-p3 1 1 0);
}
```

Author colors remain floating-point in their original space until
conversion and mapping to the existing native 8-bit sRGB painter.
Alpha is unchanged. The mapper also covers extended HSL/HWB and
explicit `color(srgb ...)` values. RGB channel clamping at the
`rgb()` grammar boundary remains unchanged.
The Web backend forwards the authored color to the browser, which can
use a different standard mapping algorithm and the actual display gamut.
Native high-precision/wide-gamut rendering and precision-preserving
cascade/interpolation are not part of this stage.

### Environment values and safe-area insets

Use `env()` in supported declarations or custom properties:

```css
.card {
  --safe-left: env(safe-area-inset-left, 0px);
  padding-left: var(--safe-left);
  padding-top: env(safe-area-inset-top, 0px);
  gap: env(unknown-name, 8px);
}
```

All four `safe-area-inset-*` names use actual host logical edge
distances; physical left/right do not swap in RTL. A known zero
does not select the fallback. Native host inset changes invalidate
styles even when the viewport dimensions remain constant. Standalone
elements without a host snapshot and unsupported environment names
use the authored fallback; without one, the winning declaration is
invalid at computed-value time. Nested `var()` and `env()` fallbacks
work in the shared ordinary, generated and rich-text cascades.
The browser evaluates its own environment values.

Ladybyte's default host already lays interactive content out inside
the safe region. Explicit CSS inset padding is **additional** padding;
it does not disable that policy or need to be added to every root.
Environment values never read the operating system's environment.
Maximum safe-area insets, titlebar overlays, keyboard/viewport
segments, text zoom, author-defined environments and SVG link
parameters are not supplied by the native hosts in this slice.
See [MDN env()](https://developer.mozilla.org/en-US/docs/Web/CSS/Reference/Values/env)
and the [CSS Environment Variables draft](https://drafts.csswg.org/css-env-1/).

Width and height set the child's outer size
including padding and CSS borders, subject to parent constraints. They override the
corresponding box limits. A CSS margin replaces the box margin.
The root fills its viewport. Borders draw inside the box. Layout uses
the panel's orientation, spacing and alignment. Overflow clips by
default. Both auto and scroll enable [scrolling](Element.md).

[API Reference · ui::Style](api:ui::Style)

### Color scheme

```css
:root { color-scheme: light dark; }
.settings { color-scheme: only light; }
```

This property is inherited. It declares acceptable color schemes, rather
than recoloring authored backgrounds and text. Native Apple controls keep
the system appearance when both light and dark are offered; a single
supported scheme requests the corresponding native appearance for the
subtree. SDL's legacy theme retains its existing palette; an installed
adaptive token theme can select its light or dark variant for a subtree.
The SDL application host queries SDL's system theme and refreshes adaptive
themes on system-theme events; standalone UI without a host defaults to
light. UIKit and AppKit obtain their native host appearance and request a
style refresh when it changes. Web uses standard browser color-scheme.
Unknown custom scheme identifiers are valid declarations but have no
native treatment. CSS-wide `initial`, `inherit`, `unset` and variable
substitution follow the shared cascade. Forced-color policy remains
separate. See the [MDN color-scheme reference](https://developer.mozilla.org/en-US/docs/Web/CSS/Reference/Properties/color-scheme).

### Light and dark colors

```css
:root {
  color-scheme: light dark;
  --surface: light-dark(#fff, #171a20);
}
Panel {
  background-color: var(--surface);
  color: light-dark(#24252a, #f3f4f6);
  border: 1px solid light-dark(#ddd, #454b53);
}
.preview-light { color-scheme: light; }
```

Native color-valued declarations resolve `light-dark(light, dark)` against
the final cascaded, inherited color scheme, independent of declaration
order, including cascade layers and variable substitution. Both branches
must be valid colors. Nested color-form selections, supported absolute
color functions, `currentColor` and system colors are accepted. Rich inline
runs can choose their own scheme; generated content, markers, placeholders
and dialog backdrops use their originating context. An inherited computed
color is not reselected by its descendants. Adaptive theme variants and
native appearance changes trigger reevaluation; fixed token-theme variants
remain fixed and legacy theme palettes are not automatically recolored.
SDL hosts with unknown system theme and standalone UI default to light.
Actual Apple appearance-change rendering remains to be verified on devices;
Web delegates to browser CSS. Image-form `light-dark()` remains separate follow-up work. See [MDN light-dark()](https://developer.mozilla.org/en-US/docs/Web/CSS/Reference/Values/color_value/light-dark).

### Author-origin rollback

For supported ordinary native declarations, `revert` discards the author
override on the element and restores the lower-precedence theme or native
default, including inherited text and direction. An individual padding or
margin edge rolls back independently, so the theme's edge is used instead of
a forced zero. For shared rich inline content, semantic defaults such as
the bold weight of Strong are restored.

    Button { padding: 8px; color: red; }
    Button.native { padding-inline-start: revert; color: revert; }

A higher-priority author reset does not revive a lower-priority author
declaration. Variable substitution can produce `revert`, and the same
case-insensitive keyword applies to the SDL-specific supported scrollbar,
overflow, background image and transition declarations. Web uses actual
browser CSS rollback. Native named layers and layer-local
`revert-layer` are described below. For supported pseudo-elements, `revert` restores the native hint,
list marker or modal scrim rather than a lower author rule. Generated
captions accept `content: revert`, `initial` or `unset` to suppress the
generated text without affecting authored children. Supported generated
box declarations accept these resets independently; `background-color:
initial` on a modal scrim remains explicitly transparent, while
`background-color: revert` restores the native scrim and leaves the modal
barrier in place. Explicit generated-box inheritance copies computed
host values, including themed padding, background, absolute preferred
and limit dimensions, and corner radii, preserving typed percentages
until the generated item's actual reference is known. It never substitutes
measured bounds for automatic sizing. For example:

    Panel.card { padding: 12px; background-color: #123456; width: 90px; }
    Panel.card::before { content: ''; padding: inherit; background-color: inherit; width: inherit; }

The generated box receives the host's computed values; declarations on
the pseudo itself still compete independently. `content: inherit` suppresses
generated content in this native subset (ordinary content replacement is
not implemented); `background-color: inherit` on a modal backdrop copies
the originating dialog’s computed background (see contextual colors above). System-text-color initial values and
computed font context remain tracked in the typed-value/typography stages,
while layer rollback remains separate.

### Resetting the supported ordinary property set

`all: initial`, `inherit`, `unset` and `revert` expand into the
supported ordinary standard properties at the declaration's cascade
priority. CSS direction and custom properties are not reset, and neither
are Ladybyte-specific nonstandard extensions. A subsequent longhand at
equal or greater priority overrides just that longhand.

    Button.reset {
      --ink: #116655;
      direction: rtl;
      all: unset;
      color: var(--ink);
      padding: 8px;
    }

`all` accepts a CSS-wide keyword (including through `var()`); a winning
invalid computed substitution uses unset semantics rather than reviving
earlier author declarations. Native reset coverage is limited to the
supported ordinary properties and their documented native defaults.
Browser CSS uses its full standard shorthand. Native rich/pseudo `all` expansion remains separate work; ordinary
`all: revert-layer` uses actual layer rollback.
See [CSS Cascade Level 5](https://www.w3.org/TR/css-cascade-5/#all-shorthand).

Native ordinary, custom-property, rich inline and presentation
pseudo-element cascades now consume the shared layer-order registry:

    @layer reset, theme;
    @layer theme {
      Button { color: #116655; background-color: #DDEEEE !important; }
    }
    @layer reset {
      Button#save { color: #810100; background-color: #EDEBDD !important; }
    }

For normal author declarations the later layer takes precedence before
specificity; for important declarations the order reverses. Unlayered
normal rules outrank named normal layers, while important unlayered
rules rank below important named layers. Element-attached inline
declarations take precedence over stylesheet declarations of equal
importance. Named layers reopen across active sheets, nested layer
paths retain tree order, and anonymous blocks are distinct.

The implemented native subset supports named layer statements
and named or anonymous blocks in packaged global and scoped stylesheets. Each native
widget uses the global/document sheets and its active nearest scope, in
their existing order; named layers reopen within that active context.
Document-global resource-free runtime `Head` styles also accept layer
statements and named, nested or anonymous blocks. Scoped runtime component
styles do not accept layer groups yet. Web uses standard browser layer
priority for both packaged and document-global runtime stylesheets.
Viewport/density/system-appearance media groups are supported; other
conditional groups remain staged. Packaged unconditional and media-conditioned
imports can assign imported rules to named or anonymous layers.

### Layered imports

    @layer reset, theme;
    @import "reset.css" layer(reset);
    @import url("theme.css") layer(theme);
    @import "local.css" layer;
    @import "wide.css" layer(theme) screen and (min-width: 700px);

Declare the layer order before the import list. Named imports reopen the
same layer, including dotted nested names; bare `layer` creates a fresh
anonymous layer at each import occurrence. Imported styles keep their
own resource URI, and any layers in an imported stylesheet nest under
the import layer. These rules participate in the same normal/important
cascade and layer-local rollback as explicit layer blocks. Web bundles
expand imports into real CSS layer blocks after rewriting resource URLs.
A media query list after the URL and optional layer conditionally applies
the imported declarations and their name-defining rules. The media
condition encloses the import layer itself: if the query is false, a new
layer introduced only by that import does not reserve a cascade position.
Native and Web packaged resource processing prepare these local resource
trees before application, rather than issuing conditional network requests.
Imports remain top-level package resources before style rules; inline
runtime imports and external URLs are prohibited. The `supports()`
import condition remains unsupported until shared feature queries exist. SDL also retains packaged
`@font-face` rules within their layers and selects matching registered
faces by normal layer order, then source order (not declaration
specificity or importance). This includes named/nested and repeated
anonymous imports. The resource adapter resolves each source against
its defining stylesheet, loading eligible candidates only as needed.
See [external styles](ExternalStyles.md#references-and-loading) for the
supported face descriptors and Pango limitations. UIKit/AppKit still do
not project packaged CSS font faces; native keyframes and registered
custom-property ordering belong to their respective implementation stages.

### Nested style rules

    Panel.card, #special {
      > Button { color: #116655; }
      &.active { padding: 12px; }
      @layer theme {
        > Label { color: #630000; }
      }
    }

    Button#save {
      padding: 4px;
      & { padding: 12px; }
      padding: 8px;
    }

The button inside the card uses the strongest selector in the parent
list, not only the matched selector. The final save-button padding is
8 pixels: declarations after a nested rule retain their source order.
Use `&` to refer to the parent, including more than once or in selector
functions; a selector without `&` implies a descendant (or its explicit
leading combinator). Top-level `&` is zero-specificity `:scope`.
Explicit nesting does not match parent pseudo-elements; direct declaration
runs retain their original per-selector specificity and pseudo-elements.

SDL and Apple portable styles use the shared normalization before
cascade/layer calculation, including packaged and resource-free scoped
LBX styles. Web packages lower the same rules before DOM selector
projection; runtime document/scoped sheets require CSSOM nested
declarations support for interleaved declarations. Runtime styles still
reject resource URLs and unimplemented grouping rules. Standard `@scope`
and `@media` are supported, and document-global runtime Head additionally
supports nested `@layer` blocks and statements. Component-scoped runtime
layer groups and other conditional groups remain staged.
See [CSS Nesting](https://www.w3.org/TR/css-nesting-1/).

### Standard CSS scope (Stage 02C3B)

A standard `@scope` rule limits matching to an authored subtree without
adding the root selector's specificity to every declaration. It is
independent of a component's existing retained LBX style boundary.

```css
.status-label { color: #444444; }

@scope (.inner-card) {
  > Label.status-label { color: #116655; }
}

@scope (.outer-card) to (.excluded) {
  :scope { padding: 8px; }
  Label.status-label { color: #810100; }
}
```

The root selector is optional (the document or retained component root
is used when omitted). The optional `to (...)` selector excludes the
matching limit and every descendant beyond it. The limit is evaluated
relative to each individual scope root; overlapping roots are evaluated
independently. A limit that explicitly matches the root (such as
`to (:scope)`) excludes that scope completely. Selectors without an
explicit root reference imply a zero-specificity descendant anchor;
leading combinators are relative to that same anchor. Use `:scope` to
match the root itself with pseudo-class specificity, or `&` to refer to
it with zero specificity under the current Cascade Level 6 draft.

Nested scope rules constrain both scopes; proximity is measured from the
innermost applicable root. Nested style rules and direct declarations
inside a scope retain source order. Direct declarations match the scope
root with zero specificity. In the example, an inner card's equal-
specificity label color wins over a later outer-card rule because the
inner root is closer. A higher specificity, cascade layer, importance,
or inline declaration still takes precedence over that proximity. A
retained LBX component sheet participates with its own boundary's
proximity, matching the outer scope used by the Web adapter.

The shared native matcher keeps the component's traversal boundary
independent of the standard scope root and evaluates ordinary,
rich-inline, generated and placeholder/marker/backdrop rules through the
same cascade. A matching root's ancestors can be referenced explicitly
where CSS allows, without leaking outside the retained component.
The Web bundler and resource-free runtime stylesheet adapter project
widget selectors in both root and limit lists, keep authored scope
groups, and preserve the outer component boundary even inside a nested
standard scope. Component sheets containing authored scopes receive a
per-owner guard and are removed when that owner discards its scope;
ordinary component sheets remain shareable. Resource functions and
escapes are still prohibited in inline runtime styles. Resource-free
`@media` groups are supported inside runtime sheets; other conditional
groups, scoped `@import` syntax and scoped registration are separate stages.

Native reference checks against the Web Platform Tests scope evaluation
and grammar cases matched 64 scope results (including a 90-level nested
scope) and all 43 valid/invalid grammar cases. The targeted scope/semantic
DOM regression also passed in Chromium 156, including nested and identical
component boundaries, dynamic roots, limits and resource rejection. The
full legacy DOM suite reached a separate browser limitation in mixed
length-percentage trigonometric math; Apple device runtime remains pending. See [CSS Cascade 6 @scope](https://drafts.csswg.org/css-cascade-6/#scoped-styles)
and [MDN @scope](https://developer.mozilla.org/en-US/docs/Web/CSS/Reference/At-rules/@scope).

### Layer-local rollback

    @layer base, overrides;
    @layer base {
      Button { padding: 8px; color: #116655; }
    }
    @layer overrides {
      Button { padding: 12px; padding-left: revert-layer; color: revert-layer; }
    }

The button restores only the previous normal layer's left padding and
text color; the other padding edges still use 12 pixels. A winning
important rollback drops the affected property's declarations in the
current layer and through the interval between its normal and important
positions. Element-attached important rollback excludes inline
declarations while retaining important stylesheet declarations.
Ordinary `all: revert-layer` expands over the supported standard
properties; a custom property rollback chooses its prior declaration
before resolving variable dependencies. Rich inline and the supported
generated captions, boxes, placeholder, marker, and scrim declarations
share the same ordering. If a prior layer has no declaration, the
native origin baseline or inherited value is used, as for revert.
The native implementation covers its current single author origin and
existing native theme/default mapping; additional user/UA origins and
animation-layer rollback are outside this slice. See
[CSS Cascade Level 5 layer rollback](https://www.w3.org/TR/css-cascade-5/#revert-layer). See the [cascade layer specification](https://www.w3.org/TR/css-cascade-5/#layer-order).
 See the [CSS cascade specification](https://www.w3.org/TR/css-cascade-5/#revert).

## Custom properties and variables

Use `--name` to define a reusable CSS value and `var(--name)` to consume
it in any property supported by the backend. Definitions work in global,
scoped and inline stylesheets, and their case-sensitive names participate
in the normal specificity and source-order cascade. An `!important` custom
property wins over normal custom declarations on the same element; an inline
important custom property takes precedence among equally important author
values. Inherited values do not retain their priority.

```css
:root {
  --accent: #810100;
  --unit: 4px;
  --frame: var(--unit) solid var(--accent);
}
button {
  color: var(--accent, red);
  border: var(--frame);
  padding: var(--spacing, var(--unit)) 12px;
}
```

Custom properties inherit through the actual element tree, including
component scope boundaries. Their references are resolved where the property
is defined, before inheritance; overriding `--accent` on a child does not
recompute an inherited `--frame`. A missing/invalid variable uses its
fallback, which may contain another `var()` or multiple component tokens.
An empty defined value differs from an undefined one. `initial` resets a
custom property to invalid, and `inherit`/`unset` use the parent's computed
value. Dependency cycles invalidate each member, including references in
unused fallback branches. Native evaluation bounds dependency depth and
expanded values (128 levels, 1 MiB per value, 8 MiB per element evaluation).

A variable's contents may be valid as a custom property but invalid for its
consumer. For example `--ink: 5px; color: var(--ink, red)` does not use `red`:
substitution succeeds but the color grammar rejects `5px`. A winning invalid
ordinary declaration computes to unset rather than revealing an earlier
cascade declaration. Inherited text uses the parent's authored value;
noninherited basic properties reset to their supported initial values (e.g.
transparent background, auto dimensions, zero spacing, medium border width).
Native-only properties return to native defaults. Malformed `var()` syntax
and malformed non-variable values still reject native stylesheet replacement
atomically. SDL, UIKit and AppKit share variable resolution and the existing
supported property grammars; Web uses browser CSS, including its broader
property support.

### Responsive media queries

Use standard `@media` rules in packaged stylesheets or resource-free runtime
LBX `<Head><Style>` and component-scoped `<Style>` blocks:

```css
.card { padding: 8px; }
@media (width >= 700px) and (orientation: landscape) {
  .card { padding: 20px; }
}
@media (width < 700px) {
  .card { padding: 8px; }
}
```

SDL and the shared UIKit/AppKit portable cascade evaluate the current logical
host viewport (including the full window bounds, not only the safe-area
content). Resize/rotation recascades ordinary widgets, supported rich and
generated presentations, and document-global registered variables. Only active
conditional layers establish cascade order; SDL's packaged font aliases use
the active face candidates with stable resource origins. Browser packaged CSS
uses its own media-query engine. Actual Apple device runtime remains unverified.

The shared evaluator covers screen/print/all media types, width and height,
orientation and aspect ratio, range comparisons including the legacy
min/max spelling, boolean and comma-separated queries, nested conditions,
and three-valued unknown-feature evaluation. Lengths use initial host font
size rather than author `font-size`, and viewport units use supplied host
dimensions. A fixed viewport is used only when there is no distinct-variant
snapshot; missing variants in an explicit snapshot remain unknown.

The native hosts provide `resolution` from physical display pixels per
logical UI unit and `prefers-color-scheme` from the host system appearance.
A selected Ladybyte theme or per-widget CSS `color-scheme` does not replace
the system preference. SDL's display-scale and theme-change events trigger
recascade; Apple portable supports live host callback changes even if the
logical viewport remains unchanged, with UIKit display-scale/appearance
and AppKit backing-scale/appearance integration. Device runtime on Apple
remains unverified.

Reduced motion, print, input and other unavailable media features remain
unknown on native until their actual host contracts exist. Initial font
metrics and `@container` remain separate work. Resource-free runtime Head and component media groups support
the same native viewport/density/system-appearance subset, including nested
selectors. Head may contain conditional global registrations and layers;
component scopes cannot declare global registrations or layer groups. Native validation still
checks supported declarations across the potential media branches.

Literal aspect-ratio comparison follows deployed browser float precision;
calculated ratios compare binary operands without relying on a platform-specific
extended-precision ABI. Current Chromium can reduce a nonintegral calculated
ratio such as `calc(4/3)` to an integer when matching; this known precision
difference is tracked separately in the browser reference test. Prefer explicit
ratios such as `4/3` for portable equality queries.

See [MDN media queries](https://developer.mozilla.org/en-US/docs/Web/CSS/Guides/Media_queries/Using)
and [Media Queries Level 5](https://www.w3.org/TR/mediaqueries-5/).

### Conditional feature queries

Packaged styles and native direct stylesheet assignment now support
`@supports` conditions. The browser evaluates packaged CSS using its own
feature queries; native Ladybyte evaluates against the actual installed
style engine. For example, a backend can use its supported scrollbar
property while leaving a fallback unchanged:

```css
Panel { padding: 8px; }
@supports (scrollbar-width: thin) {
  Panel { scrollbar-width: thin; }
}
@supports (color: red) and selector(Panel > Label) {
  @media (width >= 700px) {
    Panel > Label { color: red; }
  }
}
```

On SDL, the standard scrollbar width values are supported; the portable
Apple basic style engine does not expose that property. Queries test
specified values, not actual resource availability or the variables of a
particular widget. A false group does not apply its declarations, register
properties, reserve layer precedence or select font faces. Nested media
conditions still respond to viewport changes. Unknown feature functions
are false; native `selector()` checks every nested selector arm. The
generated FeatureLab CSS page includes a green feature-query sample with
12px padding on narrow windows and 20px on wide windows.

Runtime Head and inline component styles accept resource-free feature
groups, including media queries within them. Conditional global layer
and property registrations are Head-only. Resource functions, imports
and escapes remain forbidden even in false runtime groups; package CSS
is required for resources. Packaged `@import supports(...)` may combine
a feature query and media condition. Browser `selector()` projection
into Ladybyte widgets remains a separate stage. This is not a claim
that arbitrary standard CSS declarations work natively.

### Registered custom properties

Use the standard block form in a **document-global stylesheet** (packaged
or resource-free inline `<Style>` within `<Head>`):

```css
@property --card-padding {
  syntax: "<length>";
  inherits: true;
  initial-value: 8px;
}
@property --card-accent {
  syntax: "<color>";
  inherits: false;
  initial-value: #116655;
}
.card { font-size: 20px; --card-padding: 1em; --card-accent: blue; }
.card > Label {
  padding: var(--card-padding);
  color: var(--card-accent);
}
```

The child inherits the computed 20px padding, not a new evaluation of
`1em`, and uses the initial green accent because the accent is non-inheriting.
Missing or invalid registered declarations default according to their registration;
a variable fallback is not used if the registered variable has a valid initial
or inherited value. Font-size and line-height dependencies are evaluated lazily
with cycle detection. Registered colors preserve their functional color space;
system colors and `light-dark()` use the originating element's scheme and
palette, while symbolic `currentColor` resolves where the consuming property
uses it. Registered variables participate in supported ordinary, rich inline
and pseudo styles and in layer rollback. Registrations follow normal layer and
source precedence and are case-sensitive.

SDL and the shared UIKit/AppKit portable cascade support `*`, literal
identifiers, ordered alternatives, list multipliers and the types
`<number>`, `<integer>`, `<length>`, `<percentage>`,
`<length-percentage>`, `<angle>`, `<string>`, `<custom-ident>`,
`<time>`, `<resolution>` and `<color>`. Numeric calculations use the
same typed evaluator as ordinary declarations; nonfinite results normalize to
the supported finite domain (precise implementation limits may differ from
browsers). Actual geometry and font sizes retain their existing safe limits.
The browser evaluates global registrations using its own CSS engine.

The interoperable block form requires `syntax` and `inherits`, plus
`initial-value` unless syntax is universal. Initial values must be computationally
independent. The newer draft multi-name/statement syntax is not enabled.
Native typed image/URL/transform registrations and registered-value animation
interpolation are not implemented yet; valid unsupported typed registrations
are diagnosed rather than silently treated as universal. Component-scoped registration remains restricted, and conditional registration
is a separate stage. Resource-free document Head supports `@property` and
`@layer` while rejecting resource functions, imports, escapes and other
unsupported at-rules. For portable authoring, stay within the shared supported
subset. Packaged Web blocks preserve descriptors and validate resource URLs.
See [CSS Properties and Values API Level 1](https://www.w3.org/TR/css-properties-values-api-1/)
and [MDN @property](https://developer.mozilla.org/en-US/docs/Web/CSS/Reference/At-rules/@property).
Browser inline styles
retain their simple-value safety policy; use packaged stylesheets for complex
values and assets.

See [CSS Custom Properties](https://www.w3.org/TR/css-variables-1/) and
[MDN reference](https://developer.mozilla.org/en-US/docs/Web/CSS/Reference/Properties/--*).

## Borders and outlines

```css
button {
  border: 1px solid red;
  border-style: solid dashed;
  border-bottom: blue 3px dotted;
  border-radius: 8px 4px;
  border-top-left-radius: 12px;
}
button:focus-visible {
  outline: 2px solid currentColor;
  outline-offset: 3px;
}
```

`border` and `border-top`, `border-right`, `border-bottom`, `border-left`
accept one width, style and color in any order. Omitted components reset
to `medium`, `none` and `currentColor` respectively. A later declaration
overrides only the components it sets. For example, `border: red` clears
an earlier solid style. The shorthand leaves corner radii alone.

- `border-width`, `border-style` and `border-color` take one to four
  values in the same order as padding. Each side also has longhands
  such as `border-left-width`, `border-left-style` and `border-left-color`.
- Width accepts nonnegative logical pixels, zero, or `thin`, `medium`,
  `thick` (1, 3 and 5 pixels). Colors accept the table above and
  `currentColor`, which uses the element's text color.
- `solid`, `dashed` and `dotted` paint inside the border box. `hidden`,
  `none` and zero width reserve no space and paint nothing. A CSS width
  without an explicit style retains the legacy solid stroke. Native
  theme strokes alone remain decorative.
- Explicit width and height use border-box sizing. Visible CSS borders
  reduce the available content area before padding. Auto sizes include
  these borders. Margins remain outside the box.
- `border-radius` accepts one to four nonnegative lengths or percentages
  clockwise from top left, with an optional slash and one to four vertical
  radii. The corner longhands accept one or two values; logical corner
  aliases follow the writing direction. Percentages resolve against each
  axis of the element's actual border box, not its parent. On a
  200 × 80 box, `border-radius: 50%` produces radii of 100 × 40 pixels.
  `border-radius: 25% 10px / 10% 20px` assigns independent elliptical
  corners. Overlapping radii shrink proportionally together. Layout
  changes recompute the radii, while zero on either axis makes the corner
  square. Background fills and CSS border contours follow the corners.
  Child/image clips and hit testing remain rectangular; percentage and
  elliptical radius transitions remain a follow-up.
  See [CSS Backgrounds and Borders](https://www.w3.org/TR/css-backgrounds-3/#corners).
- `outline` uses the same component order rules. `outline-width`,
  `outline-style` and `outline-color` each take one value. Styles exclude
  `hidden`. A separate signed `outline-offset` moves the stroke away
  from the box or inward for negative values. Outlines do not affect
  layout and ancestor clips can cut them off.
- Mixed sides restart dash patterns at each side. Unequal widths use
  circular approximations at joins. The visual follow-up covers
  `double`, `groove`, `ridge`, `inset`, `outset` and `border-image`.
  These declarations currently raise an unsupported value or property error.

## Style transitions

Use the same curve directly and through a stylesheet. This example samples a
standalone tree at a controlled time. Application windows advance automatically.

```cpp
#include <ladybyte/animation.h>
#include <ladybyte/ui.h>
#include <cassert>

int main() {
  using namespace ladybyte;
  using namespace std::chrono_literals;
  auto curve = animation::Easing::easeInOut();
  auto weight = curve(animation::progress(150ms, 300ms));
  auto radius = animation::interpolate(0, 12, weight);

  ui::Context tree;
  tree.setStyleSheet(R"(
    panel { border-radius: 0; transition-property: border-radius;
            transition-duration: 300ms; transition-timing-function: ease-in-out; }
  )");
  auto& panel = tree.createElement<ui::Panel>();
  auto start = ui::Context::AnimationClock::time_point{};
  tree.advanceAnimations(start);
  auto initial = panel.style();
  assert(initial.radius == 0);
  panel.setCss("border-radius: 12px");
  auto first = panel.style();
  assert(first.radius == 0);
  tree.advanceAnimations(start + 150ms);
  auto middle = panel.style();
  assert(middle.radius == radius);
}
```

Set one `transition-property` (default `all`, or `none`), a nonnegative
`transition-duration` (default zero), a signed `transition-delay` (default
zero) and a [transition-timing-function](../css/Stylesheet.md) (default
`ease`). Use lowercase s or ms units. Lists and shorthand are deferred.

The first resolved style with transitions enabled establishes a baseline.
On subsequent resolutions, including explicit setter overrides, each changed
property starts from its current sample. Changes between reads coalesce.
An unchanged target keeps its original timing. Positive delay holds the
start value. Negative delay starts partway through. Completion gives the
exact target. Setting duration to zero, selecting none or excluding a property
snaps to the target on resolution. Detaching drops local transition state.

- Color, background (background-color), placeholder-color and border-color
  use straight RGBA channel interpolation, rounded and saturated to bytes.
  Border-radius also requests paint only.
- Width, height, border-width, padding, margin, gap and font-size request layout and paint.
  Lengths stay nonnegative and font size stays positive. Optional lengths
  interpolate only when both values are specified.
- Other changes, including font family, weight, style, images, scrollbar size/width and overflow,
  apply immediately. Navigation hooks remain synchronous.

For custom hosts, call `advanceAnimations` on the UI thread before style
resolution, paint when dirty, then include `animationDeadline()` in the
next wait. Times use steady_clock, initially at its epoch. Earlier timestamps
are ignored. A due request is consumed and renewed by the next style sample.
Active frames target 16 ms intervals. Idle trees return time_point::max().
Only visible windows contribute deadlines to Application.

## Resource stylesheets

See [external styles](ExternalStyles.md) for imports, attachment order,
scoping, inherited text properties, PNG backgrounds, custom properties,
font faces and development reload.


## UIKit CSS foundation

The iOS adapter uses the existing Ladybyte CSS AST parser, the same
native basic value/selector model, and a UIKit projection. No second
CSS language is introduced. Author inline CSS in imperative C++ with
`setCss` or in LBX with `css`; classes and IDs use the existing setters.
Manifest `[styles].global` sheets and LBX global/scoped sheets load
from packaged public `app://`/`builtin://` resources, including relative
`@import` within those resource namespaces. Imports are bounded, use
canonical package URIs only and reject missing/cyclic resources.
Layered global attachments deduplicate URI names and are reset when
the portable root is replaced. The separate imperative
`Context::setStyleSheet` API is SDL-only in this slice.

Supported on UIKit:
- Compound, relationship, structural, attribute, nested functional and
  enabled/disabled/checked state selectors, `:root`, native specificity and
  source order, nearest component scope boundary, inline overrides, and
  inherited color/font family, size, weight and style, plus custom-property
  inheritance and `var()` in these supported declarations.
- Hex and supported named colors for foreground, background and editor
  placeholder text; installed UIKit font names/system font, explicit
  font size, normal/bold and normal/italic. Unknown font names fall
  back to the system/default font with a warning.
- Logical absolute and font-relative lengths for width, height, margin, padding
  and panel gap; percentages for width/height and min/max dimensions when
  the containing axis is definite. CSS dimensions describe the surface including uniform
  borders and padding, overriding the corresponding Box limits subject
  to host/panel constraints. Native compound controls retain their
  internal UIKit sizing.
- Uniform solid borders, circular and elliptical corner radii including
  percentages and logical corner aliases, `none`, `hidden`, `currentColor`
  and the corresponding shorthand/longhands. Nonuniform or elliptical
  authored corners use a separate shape layer with uniform border thickness,
  refreshed against actual native surface bounds.
  UIKit paints a separate surface; explicit button background or
  frame CSS replaces the native button chrome. Editor styling does not
  replace its native text input model. Clearing CSS restores native
  defaults for unspecified values.
- `color` sets text/foreground independently of `background` or
  `background-color`; it no longer replaces UIKit's general control tint.
  Buttons use independent dynamic system foreground and neutral fill defaults.
  Explicit `background-color: transparent` removes that fill, while removing
  the declaration restores the default. Slider, progress and switch track
  colors still use their documented foreground projection.
- The root's authored background paints the full scene (including outside
  the safe area). Child backgrounds do not inherit. Removing/hiding the
  root or clearing its background restores the host's default appearance;
  translucent backgrounds are painted only once, not on both layers.

For example, the same LBX can use:

```cpp
<Panel css="background:#EDEBDD; padding:12px; gap:8px">
  <Label css="color:#810100; font-size:20px; font-weight:bold">Now playing</Label>
  <Button css="background:#630000; color:white; border:1px solid currentColor; border-radius:6px; padding:8px">Play</Button>
</Panel>
```

For a visual iOS regression check, use a manifest global stylesheet with:

```css
:root { color: #000000; background-color: #EDEBDD; }
#cotton { background-color: #EDEBDD; }
#accent { color: white; background-color: #630000; }
#transparent { background-color: transparent; }
```

A default button should retain its neutral system fill when only `color`
is inherited; an explicit button fill must remain independent of text color.
An `id="accent"` button should be maroon with white text, and an
`id="transparent"` button should show the parent background. Toggle the
styles off to check restoration, and inspect the scene edges and safe area.

This is not full SDL or browser CSS parity. Mixed-side borders, dashed
and dotted strokes, outlines,
media queries, transition/animation,
overflow/layout extensions, CSS background images, and bundled `@font-face` are not projected yet.
Unsupported selectors/declarations are skipped with a deduplicated
diagnostic in the UIKit log; malformed CSS and invalid values for
supported properties throw (inline replacement validates first).
The starter's background-image rules are therefore reported rather
than breaking an otherwise usable page. Native SDL and Web retain
their existing behavior. The C++ style/cascade and packaging tests run
without an Apple device; actual UIKit rendering, focus, Dynamic Type
and Xcode building still require verification.


## AppKit CSS foundation

The opt-in macOS AppKit backend shares the Apple style cascade, native value
parser, global/scoped sheets and relative packaged imports with UIKit. It
supports basic selectors, foreground and background colors, text font family,
size/weight/style, dimensions, margin, padding, gap and uniform solid borders
and corners. The scene background is separate from the root content's safe
area and is painted once. No CSS rule is required for native styling.

Use `color` to change text independently of a push-button's native material.
An authored push-button background or frame replaces its system bezel with
an authored surface; removing those declarations restores the native bezel.
Sliders use the system track fill customization where the appearance supports
it. NSProgressIndicator retains its native bar tint; CSS colors can style its
surrounding surface, not replace the progress material. Checkbox, switch and
radio glyphs remain standard native controls. AppKit editors project font, text and placeholder colors; closed dropdowns support font, text and authored surface styling while their popup rows retain system styling. AppKit SpinBox projects font and text color into its number field; its stepper keeps the native system appearance and the enclosing surface uses common CSS dimensions, padding and borders.

On macOS 26+ SDK/OS combinations, normal toolbar buttons use `NSBezelStyleGlass`;
ordinary controls let AppKit select their appearance. The current CSS subset
cannot change the Liquid Glass material, add custom glass surfaces or perform
responsive media-query layout. Unsupported CSS is diagnosed as in UIKit.
See [macOS AppKit projects](../application/Projects.md#native-macos-appkit-applications-experimental).


## Scoped inline LBX styles

Place literal CSS in a built-in visual root returned by your component,
not directly inside an opaque custom component invocation. Its Style child does not create
a widget or take up layout space:

```xml
<Panel class="player">
  <Style>
    /* Shared scoped rules */
    .player { padding: 16px; }
    Button { border-radius: 8px; }
  </Style>
  <Label>Now playing</Label>
  <Button>Play</Button>
</Panel>
```

The root can match its own rules; nested Style and custom component
boundaries prevent direct selector matches from leaking across
components. Standard inherited text properties can still flow through
the ancestry. Outside siblings are unaffected. Multiple blocks follow
source order, after lexical scoped sheets; global and author stylesheet
specificity and per-element declarations follow the existing cascade.

Component inline Style uses the resource-free runtime CSS subset, including
nested selectors, standard `@scope` and responsive `@media` groups.
Ordinary CSS comments and braces are literal (not C++ interpolation).
Use packaged `@style scoped` styles for imports, URLs, fonts and other
resource-dependent rules. Runtime component layer and registration rules,
other unsupported at-rules and escaped resource names are rejected.
Document Head separately permits global `@layer` and `@property`.
Selector/property support remains backend-specific as
documented above; Web uses actual CSS scope rules, while SDL and Apple's
backends use their shared cascade. A Style inside Head remains document-wide.

The shared C++ declarative equivalent is
`withStyles(Panel(Button("Play")), {}, {inlineStyleSource("Button { border-radius: 8px; }")})`.
Inline sheets are attached to a retained description, replaced with it
on reconciliation, and removed when the scope is removed.
## Logical sizing and edges

Logical properties follow the element's computed `direction` rather than
hard-coded left/right sides. Ladybyte currently uses the horizontal-tb writing
mode: block-start is top, block-end is bottom, inline-start is left in LTR and
right in RTL. Locale changes update layout without rebuilding widgets.

```css
:root { direction: rtl; }
.player {
  inline-size: 240px;
  min-inline-size: 160px;
  max-block-size: 80px;
  padding-inline: 8px 16px;
  padding-block: 4px;
  margin-inline-start: 10px;
  border-inline-start: 2px solid currentcolor;
  border-start-end-radius: 6px;
  align-self: start;
}
```

The supported native/portable aliases are:

- `inline-size`, `block-size`, `min-inline-size`, `max-inline-size`,
  `min-block-size`, `max-block-size` (nonnegative absolute or font-relative lengths or percentages of a definite axis; `auto` for preferred
  and minimum sizes; `none` for maximum sizes).
- `padding-inline`, `padding-block`, `margin-inline`, `margin-block`,
  their `-start` / `-end` longhands, and corresponding physical longhands.
  One or two nonnegative absolute or font-relative lengths in the logical shorthand specify
  start then end; physical shorthand continues to accept one to four.
- `border-inline`, `border-block`, their `-start` / `-end` sides and
  `-width`, `-style`, `-color` subproperties. Axis width/style/color
  shorthands take one or two values. Axis border shorthand sets the same
  complete border on both sides.
- `border-start-start-radius`, `border-start-end-radius`,
  `border-end-start-radius`, `border-end-end-radius`.
- `align-self: auto|start|center|end|stretch` on native panel children (also
  accepts flex-start/flex-end). This overrides the imperative child cross-axis
  alignment while remaining direction-aware; auto restores the imperative default. This is not a full flexbox or
  grid implementation.

Logical declarations use the final computed direction even when a declaration
of `direction` follows them. Physical and logical aliases share the same
cascade slots: higher specificity or later declaration order wins on each
affected edge independently. Custom properties are substituted before the
logical shorthand is computed; an invalid computed value resets its affected
edges to the CSS initial/inherited value.

Native sizing is border-box. CSS minimum/maximum sizes constrain CSS preferred
sizes. Authored CSS padding/margins preserve unaffected theme/imperative sides.
Apple adapters share the computation, but their existing native rendering
limits (including nonuniform strokes and corner radii) still apply. The actual
browser CSS engine implements these properties directly. Vertical writing
modes, percentage edges and corners, intrinsic-size keywords, negative margins, full computed
alignment, logical inset/positioning, flexbox and grid are separate work.

One existing backend distinction is worth noting: auto-direction text leaves
(Labels/TextInputs/TextAreas) derive browser CSS direction from their own text
when no direction was authored; native layout retains the inherited UI
direction while its text shaping independently detects paragraph direction.
Use an explicit `direction` on those controls if their logical edges must
match exactly across the browser and native layout. Mixed-language text-node
rendering itself continues to follow the direction rules above.
