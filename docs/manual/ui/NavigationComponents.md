# Navigation components

The APIs on this page describe native UI; they are not yet implemented by the Web backend.

The example library in `examples/navigation/components.lbxh` uses normal
LBX functions in namespace `navigation`. Enable `LADYBYTE_BUILD_LBX` in a
top-level build, link `ladybyte-navigation-components` and include
`<components.lbxh>`. The example stylesheet is `examples/navigation/navigation.css`.
These components have no global registration. Call them in C++ with the
props aggregate first, followed by child descriptions, or use equivalent LBX.
Keep props in declaration order. The library uses the normal [declarative
lifecycle](api:ui::declarative::Description) and [navigation events](Navigation.md).
It does not add component-specific dispatchers.

## NavigationStack

`<NavigationStack controller={pages} empty="Select a document"/>` wraps one
scope and outlet. The caller establishes the root with reset. Use push,
pop, replace and back on the same controller. Guards, retained content and
focus follow its policies. Use `NavigationStack({pages, "Select a document"})`
from C++.

## TabBar and TabView

TabBar accepts `vertical` and header children. The horizontal toolbar scrolls
and the vertical group wraps. TabView accepts a dedicated controller, a
vector of Tab records, optional vertical and automatic flags and a close
callback. Each Tab has an ID, label, disabled flag and closable flag.
A close button requests removal by ID. The caller updates the vector and
selects a surviving page. IDs must be unique.

```cpp
std::vector<Tab> tabs{{"scene","Scene"},{"code","Code",false,true}};
return <TabView controller={documents} tabs={tabs} automatic close={closeTab}/>;
```

Manual activation uses the button's Clicked event. Automatic activation
also responds to keyboard FocusGained. Switching replaces the local visit
and builds content on demand. Keep editable values in State per document.
Replacement discards the old visit even with KeepAlive. For independent
stacks, store a controller per tab and return NavigationStack from each
factory. No drag reordering is provided.

## Sidebar

`Sidebar(std::move(link))` creates a scrollable vertical FocusScope with
containment and wrap. Supply links or nested AccordionNavigation children.
Place images beside links in a Toolbar. Use the sidebar class for the panel
and active-route for matching links.

## NavigationBar

`<NavigationBar><Button onClick={back}>Back</Button></NavigationBar>`
uses a horizontally scrollable Toolbar with class navigation-bar. Pass
links and commands in display order. Standard button events and focus apply.

## NavigationRail

`NavigationRail(std::move(item))` wraps a vertical focus group. Place compact
buttons, image descriptions or short links inside. The rail class controls
appearance. The component adds no icon loader.

## BottomNavigation

`BottomNavigation(std::move(link))` creates a horizontal toolbar styled with
bottom-navigation. Put it after an expanding page in a vertical Panel to
position it at the bottom. It has no window-level positioning policy.

## NavigationDrawer

`NavigationDrawer({open, bounds, false, true}, std::move(items))` binds a
State of bool to a Dialog at the supplied context rectangle. Set bounds
at the left or right edge when the viewport changes. The modal flag defaults
to true. Dismissal by Escape or outside click updates the binding through
Closed. Dialog owns focus containment and restoration. Persistent mode
uses a visible or hidden panel in layout. Style either form with drawer.

## Breadcrumb

`Breadcrumb({pages, labels, " / "})` derives clickable ancestors from the
current slash path. Labels map paths to display text. Query data is omitted.
Register ancestor destinations separately. The separator defaults to a
slash. The breadcrumb toolbar scrolls on overflow. For an explicit trail,
compose links and labels in NavigationBar.

## TreeNavigation

`TreeNavigation(std::move(branch))` creates a contained focus group with
type-ahead, wrapping and scrolling. Compose hierarchy with accordions.
Arrow keys use spatial navigation when enabled. Use Enter or Space on a
branch header to toggle expansion. Selection follows each link's controller.

## AccordionNavigation

`AccordionNavigation({open, "Assets"}, std::move(children))` toggles a
State of bool on header Clicked. Its content stays mounted while hidden.
Use independent states for multiple open groups. The expanded and collapsed
classes follow visibility. The application coordinates exclusive groups.

## NavigationSplitView

`NavigationSplitView(std::move(master), std::move(detail))` places two
descriptions in an expanding Toolbar. Bind master links to a separate
detail controller. Use the detail outlet's empty property before selection.
Set constraints on children for sizing. There is no drag handle or automatic
compact layout.

## Stepper

`Stepper({steps, index})` renders labels in a toolbar. The zero-based current
index determines completed, current-step and pending classes. This strip
is informational. Put validation and selection controls in its parent.

## Wizard

`Wizard({pages, steps, valid, cancel, finish})` renders Stepper, outlet and
Previous, Next or Finish, and Cancel controls. The current destination must
be in the ordered vector of step IDs. The caller can compute conditional
steps during render. Previous pops and Next pushes. A false valid flag blocks
advancement. Omitted finish and cancel functions disable their buttons.
Use controller guards to validate alternate navigation paths.

## Pagination

`Pagination({page, count, 2})` takes one-based State of int, a known positive
page count and a nonnegative visible radius. Keep page inside the range.
First, Previous, numbered, Next and Last buttons set the state without
using history. The current and out-of-range buttons are disabled.

## Menu commands

`destinationCommand(pages, "Settings", "/settings")` returns a MenuItem
with a weak controller capture. The existing MenuInvoked event calls
navigate. Use the native [menu API](MenuBar.md) for accelerators and popups.
