# UI styles

Use [Context](Context.md) to style the tree and [Element](Element.md) to
override individual widgets. Ladybyte uses the [CSS parser](../css/Stylesheet.md)
and draws supported properties with its own renderer.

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

Theme defaults precede author CSS. Selectors compare ID, class or
pseudo-class, then type specificity. Later rules of equal specificity win.
Inline declarations precede explicit widget setters. MenuBar retains its
independent theme and rejects inline CSS.

Each call replaces the previous sheet or inline declarations. Pass an
empty string to clear that layer. Invalid or unsupported declarations
throw `std::invalid_argument` and preserve the previous layer.

## Supported syntax

Use one selector per rule. Choose `*`, `element`, `label`,
`button`, `panel`, `toolbar`, `checkbox`, `radiobutton`, `switch`, `slider`,
`spinbox`, `combobox`, `select`, `colorpicker`, `datepicker`,
`progressbar` or `separator`. Types match exactly. In-window overlays
use panel styles. A single class (`.active`) or ID (`#title`) matches
case-sensitive names of ASCII letters, digits, underscores and hyphens.
Use `setClasses({"active"})` and `setId("title")` on the element.
Use [focus pseudo-classes](FocusManager.md) alone or after one selector.
No selector lists, other compound selectors, other pseudo-classes,
nested rules, inline at-rules, SCSS or `!important` are evaluated.

| Properties | Values |
| --- | --- |
| color, background, background-color | #RGB, #RGBA, #RRGGBB, #RRGGBBAA, black, white, red, green, blue, transparent |
| width, height | Nonnegative px lengths or zero |
| gap | A single nonnegative length overriding panel spacing |
| padding, margin | One to four nonnegative lengths in CSS top, right, bottom, left order |
| font-size | Positive px length |
| font-weight | normal or bold |
| font-style | normal or italic |
| overflow | hidden, auto or scroll |

Pixels are logical units. Width and height set the child's outer size
including padding and CSS borders, subject to parent constraints. They override the
corresponding box limits. A CSS margin replaces the box margin.
The root fills its viewport. Borders draw inside the box. Layout uses
the panel's orientation, spacing and alignment. Overflow clips by
default. Both auto and scroll enable [scrolling](Element.md).

[API Reference · ui::Style](api:ui::Style)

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
- `border-radius` takes one to four circular lengths clockwise from
  top left. Use `border-top-left-radius`, `border-top-right-radius`,
  `border-bottom-right-radius` or `border-bottom-left-radius` to replace
  a single corner. Overlapping radii scale down together. Background
  fills follow the corners. Child clips and background images remain
  rectangular. Percentages and elliptical radii are unsupported.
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
- Other changes, including font family, weight, style, images and overflow,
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
