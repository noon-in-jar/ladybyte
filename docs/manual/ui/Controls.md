# Form controls and indicators

Include `<ladybyte/ui.h>` and link `ladybyte::ui`. Each control is an
[Element](Element.md) and follows the same main-thread ownership, layout,
CSS and input rules as [Button](Button.md). Create it through a panel or
context and borrow it only while attached. Control setters are silent.
User changes publish typed events synchronously through `events`. Retain
each connection and defer removal until dispatch finishes.

```cpp
ui::Context context;
auto& panel = context.createElement<ui::Panel>();
auto& slider = panel.createElement<ui::Slider>();
auto& progress = panel.createElement<ui::ProgressBar>();
slider.setRange(0, 100, 5);
auto connection = slider.events.subscribe<ui::ValueChanged>(
  [&progress](const auto& event) { progress.setValue(event.value); });
```

## Widget reference and platform availability

Each widget page includes an imperative example and declarative syntax.
Native means the shared SDL UI renderer for Windows, macOS, Linux and Android. UIKit means the iOS adapter. AppKit is the opt-in macOS backend (`--backend appkit`). Availability describes implemented source, not verification on every OS; the Apple adapters still require platform testing.

| Widget | SDL native | Web | UIKit (iOS) | AppKit (macOS, experimental) |
| --- | --- | --- | --- | --- |
| [CheckBox](CheckBox.md), [RadioButton](RadioButton.md), [Switch](Switch.md) | Yes | Yes | Yes | Yes |
| [ComboBox](ComboBox.md), [Select](Select.md) | Yes | Yes | Yes | Yes |
| [Table, Caption, Colgroup, Col, Thead, Tbody, Tfoot, Tr, Th, Td](Tables.md) | Yes | Yes | Yes | Yes |
| [Details and Summary](Details.md) | Yes | Yes | Yes | Yes |
| [ColorPicker](ColorPicker.md), [DatePicker](DatePicker.md) | Yes | Yes | Yes | Yes |
| [Slider](Slider.md), [ProgressBar](ProgressBar.md) | Yes | Yes | Yes | Yes |
| [SpinBox](SpinBox.md), [Separator](Separator.md) | Yes | Yes | Yes | Yes |
| [TextInput](TextInput.md), [TextArea](TextArea.md) | Yes | Yes | Yes | Yes |

## Layout, display and auxiliary widgets

| Widget | SDL native | Web | UIKit (iOS) | AppKit (macOS, experimental) |
| --- | --- | --- | --- | --- |
| [Panel](Panel.md) | Yes | Yes | Yes | Yes |
| [Semantic containers](SemanticElements.md) | Yes | Real HTML tags | Native container views | Native container views |
| [Forms](Forms.md), Fieldset, Legend, Output, Meter | Yes | Real HTML tags | Native views | Native views |
| [Semantic lists](Lists.md) | Yes | Real HTML tags | Native stack + markers | Native stack + markers |
| [Toolbar](Toolbar.md) | Yes | Yes | Yes | Yes |
| [Label](Label.md), [Button](Button.md) | Yes | Yes | Yes | Yes |
| [Element](Element.md) | Yes | Imperative base only; no generic declarative factory | Imperative base only | Imperative base only |
| [Image](Image.md) | Yes | Yes; shared URI, alt and fit | Yes | Yes |
| [Picture / Source](Picture.md) | Yes; ordered resource selection | Yes; picture/img | Yes; UIImageView | Yes; NSImageView |
| [Canvas](Canvas.md) | Yes | Yes, Canvas2D | Yes, CoreGraphics | Yes, CoreGraphics |
| [ScrollBar](ScrollBar.md) | Yes | Not yet | Not yet | Not yet |
| [MenuBar, Menu and MenuItem](MenuBar.md) | Yes | Not yet | Not yet | Not yet |
| [FocusScope](FocusManager.md), [Overlay](Overlay.md) | Yes | Not yet | Not yet | Not yet |
| [Portal](Portal.md) | Yes | Basic | Basic | Basic |
| [Popup / Popover](Popup.md), [Dialog](Dialog.md) | Yes | Basic | Basic | Basic |
| [Tooltip and TooltipContent](Tooltip.md) | Yes | Not yet | Not yet | Not yet |

The native [navigation component library](NavigationComponents.md) is a
separate example built from these widgets. See [Declarative UI](Declarative.md)
for builder syntax and [Web](../application/Web.md) for browser-specific
properties and the portable API subset.

All LBX snippets assume `#include <ladybyte/ui/declarative.h>` and
`using namespace ladybyte::ui::declarative;` in an LBX source file.
Imperative snippets assume `#include <ladybyte/ui.h>` and
`using namespace ladybyte;`, with `panel` an existing `ui::Panel`.

## Choosing a value

- [CheckBox](api:ui::CheckBox) and [Switch](api:ui::Switch) accept an
  optional caption and initial boolean. Release over the control, or
  press Space or Enter while focused. Read `checked()` and call
  `setChecked(bool)`. [CheckedChanged](api:ui::CheckedChanged) contains
  `checked`. CheckBox alone also supports a mixed indicator with
  `setIndeterminate(bool)`; neither programmatic setter emits a user
  event, and actual activation clears mixed before toggling checkedness.
- [RadioButton](api:ui::RadioButton) uses the same API. A checked radio
  stays selected when activated again. Direct siblings with equal group
  names are exclusive, including the default empty name. Set the group
  with `setGroup` before checking. Choosing one silently clears its peers.
  Only the newly selected button emits the change. A group can start empty.
  UIKit uses native button and switch activation; hardware keyboard and
  VoiceOver behavior still need device verification.
- [ComboBox](api:ui::ComboBox) and [Select](api:ui::Select) are single-choice
  dropdowns. Both own their labels and expose the same API. Set them with
  `setItems({"Mic", "Line"})`. The initial `selectedIndex()` is -1.
  `setSelectedIndex(-1)` clears selection. An invalid index throws
  `std::out_of_range`. Replacing the list preserves a valid index.
  [SelectionChanged](api:ui::SelectionChanged) carries the chosen `index`.
  Click or press Enter or Space to open. Use Up, Down, Home, End or
  the wheel to highlight a choice, then click or press Enter to commit.
  Escape or focus loss cancels. With the list closed, navigation keys
  select directly. The native popup shows up to eight rows above or below the
  control and needs room for at least one full row. It is painted within
  the context and owns no additional platform window. Web uses the browser's
  real select popup. UIKit uses an anchored, scrollable UITableView with at most eight visible
  rows and native cell recycling. AppKit uses a native transient NSPopover with a fixed-height, reusable NSTableView. None of these backends pushes surrounding
  UI when it opens.

## Palette and calendar

[ColorPicker](api:ui::ColorPicker) and [DatePicker](api:ui::DatePicker)
accept an optional initial value. Read `value()` and call `setValue(value)`
to update the field silently. SDL's `isOpen()` queries its own popup.
The Web, UIKit and AppKit adapters use platform pickers; open-state
introspection is currently SDL-specific.

```cpp
auto& ink = panel.createElement<ui::ColorPicker>(ui::Color{255, 0, 0});
auto& start = panel.createElement<ui::DatePicker>(std::chrono::year{2024}/2/29);
ui::Color brush = ink.value();
auto change = ink.events.subscribe<ui::ColorChanged>([&brush](const auto& event) {
  brush = event.value;
});
```

On SDL, all four selection controls take Tab and pointer focus by default. Click
a picker or press Enter or Space to open it. Focus stays on the field.
Arrow keys move the highlight. Click a swatch or day, or press Enter or
Space to commit. Only a changed value emits an event. Escape, clicking
the field again or moving focus away discards the preview.

- ColorPicker defaults to opaque black. It displays any `ui::Color`
  (8-bit RGBA) and on SDL offers 16 fixed opaque colors in a four-by-four grid.
  If the current color is absent, highlighting starts at black. Home and
  End jump to the first and last swatches. [ColorChanged](api:ui::ColorChanged)
  carries the new color in `value`.
- DatePicker uses `std::chrono::year_month_day` and defaults to 1970-01-01.
  Invalid dates and years outside 1–9999 throw `std::invalid_argument`.
  The SDL calendar starts on Monday. Left and Right move by day, Up and Down
  by week, Home and End to the first and last day of the month. Page Up,
  Page Down and the header arrows change months, clamping to the last
  valid day. [DateChanged](api:ui::DateChanged) carries the date in `value`.

SDL popups match the field width. Allow at least 72 units of width for the
palette and 126 for the calendar. They need at least 72 and 144 units
respectively above or below the field to open.

## Numbers and indicators

[Slider](api:ui::Slider), [SpinBox](api:ui::SpinBox) and
[ProgressBar](api:ui::ProgressBar) use [Range](api:ui::Range).
The defaults are 0 to 100 with step 1. Set bounds with
`setRange(minimum, maximum, step)`. Bounds must increase, the span
must be finite and the step must be positive and finite. `setValue`
clamps finite inputs. Invalid ranges and nonfinite inputs throw
`std::invalid_argument`. Read the current number with `value()`.

Slider tracks a captured pointer continuously. SpinBox has minus and
plus buttons. For both, arrow keys step and Home and End select the
limits. [ValueChanged](api:ui::ValueChanged) carries the new `value`.
In a focused native SpinBox type a decimal using digits, an optional leading
minus and a period. Backspace removes the last character. Enter commits
a valid draft. Escape, pointer down or focus loss discards it. Entry uses
logical key codes and has no clipboard, IME or cursor editing support.
Web uses a browser-editable decimal draft, with the same committed value
and silent setter semantics. AppKit pairs an editable NSTextField with
a native NSStepper; its field editor and accessibility actions use the
same shared numeric model. See [SpinBox](SpinBox.md).

ProgressBar displays the filled fraction, including an empty determinate
track at its minimum on Web. Explicit `setIndeterminate(true)` shows activity and leaves the stored numeric value intact. [Separator](api:ui::Separator)
draws a one-unit rule. Its default orientation is horizontal. Pass
`ui::Orientation::Vertical` to separate toolbar children. Both controls
are passive and take no pointer focus.

## Declarative UI and LBX

Native [declarative builders](Declarative.md) expose the same names.
The example below uses shared controls across the backends; individual widgets document platform-specific presentation. Set properties
with `.checked(true)`, `.group("channel")`, `.range({0, 100, 5})`,
`.value(50)`, `.items({"Mic", "Line"})` and `.selectedIndex(0)`.
Use `.onChange(callback)` for the control's typed event. Bindings flow
from State to the control. Update State from the callback for two-way
interaction. The mounted tree owns the event connection. String bindings on
[TextInput](TextInput.md) and [TextArea](TextArea.md) are two-way; numeric,
checked, selection, color and date bindings are one-way.

```cpp
#include <ladybyte/ui/declarative.h>

inline auto AudioControls() {
  using namespace ladybyte::ui::declarative;
  State<double> volume{50};
  auto changed = [volume](const auto& e) { volume.set(e.value); };
  return <Panel>
    <CheckBox checked>Audio</CheckBox>
    <RadioButton group="channel" checked>Left</RadioButton>
    <RadioButton group="channel">Right</RadioButton>
    <Switch>Monitor</Switch>
    <ComboBox items={std::vector<std::string>{"Mic", "Line"}} selectedIndex={0} />
    <Select items={std::vector<std::string>{"Mono", "Stereo"}} selectedIndex={1} />
    <ColorPicker value={ladybyte::ui::Color{255, 0, 0}} />
    <DatePicker value={std::chrono::year{2024}/2/29} />
    <Separator />
    <Slider bind:value={volume} onChange={changed} />
    <SpinBox bind:value={volume} onChange={changed} />
    <ProgressBar bind:value={volume} />
  </Panel>;
}
```

Both dropdowns support `bind:selectedIndex`. For the pickers use
`bind:value` with `State<ui::Color>` or `State<std::chrono::year_month_day>`.
The built-in LBX tags are unqualified. A qualified custom component such
as `sample::ColorPicker` continues to receive its own props.

Use `bind:checked` with boolean State and `bind:selectedIndex` with integer
State. In C++ use `bindChecked`, `bindSelectedIndex` or `bindValue`.
The C++ factory `Separator(ui::Orientation::Horizontal)` describes a rule.
The existing zero-argument `Separator()` describes a menu separator.
[LBX](../lbx/Language.md) selects the menu form for a direct child of
`Menu` and the layout form elsewhere.

## File selection

[FileInput](FileInput.md) grants read-only access to user-selected files across
the native and Web renderers. It supports multiple selection, chooser type
hints, cancellation, failures, and explicit bounded byte reads, without
exposing filesystem paths or automatically uploading documents.
