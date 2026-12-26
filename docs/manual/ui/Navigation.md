# UI navigation

The APIs on this page describe native UI; they are not yet implemented by the Web backend.

Include `<ladybyte/ui/navigation.h>` and link `ladybyte::ui`. A controller owns
one local history, registry and set of prepared descriptions. The
[declarative tree](Declarative.md) owns mounted widgets. Run both on the
UI thread. Neither needs a native window.

## NavigationController

Create a controller once in a component constructor or host. Keep a strong
reference through synchronous calls. Use weak captures for callbacks stored
on the controller. A factory must copy anything it needs after returning.
The entry argument is borrowed only for the call.

```cpp
namespace d = ladybyte::ui::declarative;
using namespace ladybyte::ui;
auto pages = std::make_shared<NavigationController>();
pages->add("home", {[](const NavigationEntry&) {
  return d::Button("Home");
}});
pages->add("/asset/:id", {[](const NavigationEntry& entry) {
  return d::Label(entry.route.path.at("id"));
}});
auto result = pages->reset("home");
if (result) {
  d::setContent(context, d::NavigationScope({pages, "main"},
    d::NavigationLink({pages, "/asset/42"}, "Inspect"),
    d::NavigationOutlet({pages, "No asset"})));
}
```

| Call | Effect |
| --- | --- |
| `navigate(name, parameters, state)` | Push by default. Set `replaceByDefault` to replace. |
| `push` | Drop the forward branch and append a fresh visit. |
| `open(destination, options, replace)` | Push or replace using explicit per-request settings. |
| `replace` | Change the cursor's visit in place with a fresh ID. Preserve forward entries. |
| `reset` | Remove every visit and establish a new root. |
| `back`, `forward` | Move the cursor while keeping entries. |
| `pop` | Remove the current and forward visits and select the previous one. |
| `popTo(name)` | Keep the nearest earlier matching visit and everything before it. |
| `popToRoot` | Keep the oldest surviving visit. |
| `clearHistory` | Keep only the current visit. Sends history notifications without a destination change. |

Inspect `NavigationResult::phase` and `reason` on failure. Only Completed
converts to true. A missing predecessor, successor or target fails. Set
`duplicates` to Allow, Reject or Replace for consecutive pushes with equal
names and parameters. The default allows multiple independent visits.
A push trims the oldest entries to `historyLimit` (64 by default).
Use a positive limit. Disabling the controller cancels requests.

## NavigationHistory and NavigationEntry

`current()`, `previous()` and `history().next()` return nullable borrows.
Read them again after changes. `canGoBack()` and `canGoForward()` test cursor
availability. Reading history during render subscribes the component.
An entry has a controller-local ID, destination string, caller parameters,
explicit state, route match, focus ID and scroll offsets. Parameters and
state accept bool, int, double and string values. Use `save(values)` to
replace current explicit state for future visits. Keep live editing state in
a declarative State when a widget should update immediately.

Copy `snapshot()` for an in-memory checkpoint including live scroll offsets.
`restore(snapshot)` gives visits fresh IDs and resolves the active destination
again. Bad cursors, oversized snapshots and unresolved active destinations
fail without replacing the live history. Other entries resolve on traversal.
A snapshot can contain sensitive data. It has no disk format. Filter data
before storing it externally. Keep separate checkpoints for nested scopes.

## Router, Route and Routes

An identifier such as `inventory` directly selects a registered factory.
A leading slash selects routing. LBX compiles the following initializer with
its ordinary custom component and C++ expression rules.

```cpp
using namespace ladybyte::ui::declarative;
auto pages = Routes(
  <Route path="/" component={[](auto&){ return <Label>Home</Label>; }}/> ,
  <Route path="/asset/:id" component={[](auto& e){
    return <Label>{e.route.path.at("id")}</Label>;
  }}/>
);
```

Call `Router::add` and `match` separately to test a table. Matching compares
segments from left to right. Static text outranks required `:id`, then final
optional `:id?`, then final `*path`. A complete match wins over an omitted
suffix. Register a parent path explicitly for default content. One trailing
slash is ignored. Decoding follows splitting, so an escaped slash remains in
its parameter. Query strings are separate and the last repeated key wins.
A plus sign is literal. Bad percent escapes, repeated parameter names and
ambiguous registrations throw invalid_argument. Controller navigation
reports bad input as Failed. Use `redirect("/old", "/new")` for exact
redirects and `fallback("missing")` for unmatched paths. Redirects replace
the destination and keep caller parameters. Cycles or more than 16 visited
addresses fail. Routes never access the resource VFS.

## NavigationScope and NavigationRegion

`<NavigationScope controller={pages} id="main">` creates a panel that owns
a shared reference to the controller. Put independent scopes inside pages
or beside each other. Pass the intended controller explicitly to links and
outlets. `NavigationRegion::resolve(element, "main")` searches the element
and its ancestors. Omit the name for the nearest region. Start at the
region's parent for the outer scope. Missing ancestors return an empty
shared pointer. Keep controllers local to one UI context. Explicit shared
pointers do not enforce window isolation.

## NavigationOutlet

`<NavigationOutlet controller={pages} empty="Pick an item"/>` mounts a
reactive component and a normal panel. The empty string defaults to blank.
Use one outlet per name and controller. Add secondary factories to
`Destination::outlets` before registration. For example, assign a factory to
`page.outlets["aside"]` and use
`<NavigationOutlet controller={pages} name="aside"/>`. Every registered
factory prepares its own description before commit. An absent secondary
view shows the empty label. Only the default outlet restores focus and
scroll. Set `error` to a message for failed initial navigation. A later
failure leaves the previous page visible. A component's constructor arguments apply on
first mount. Change its key when replacing the controller. Repeated renders
with the same key preserve mounted identity. A successful request schedules
reconciliation. Call `context.update()` after input in a custom host.

A destination factory builds a description before commit. Unknown targets,
guard failures and standard exceptions from factories leave the prior
history and mounted subtree intact. Exceptions during subsequent native
construction, binding or child rendering follow the declarative driver's
normal tree-clearing contract. The controller cannot roll those back.

Recreate drops the old widget tree. PreserveState also recreates widgets
and uses the explicit entry data available to all policies. KeepAlive hides
and retains the keyed subtree until history removal or eviction. At most
`retentionLimit` inactive entries survive (default 8), in order of last
deactivation. Hidden descendants lose input and focus. Hiding a page
dismisses its child popups through the existing overlay policy.

## NavigationLink

```cpp
<NavigationLink controller={pages} to="/settings" prefix>Settings</NavigationLink>
```

The returned Button handles pointer release, Enter and Space. Supply
`parameters`, `replace`, `prefix`, `disabled`, `class`, `id` and `options`
in that order as needed. The class property supplies one extra class name.
The default match compares the destination string. Prefix matching ignores
the query and requires a slash boundary. Matching does not compare the
separate parameter map. Use the existing [stylesheet loader](ExternalStyles.md)
and [resource syntax](../../cookbook/Resources.md).

```css
.navigation-link { padding: 8px; }
.active-route { background: #254981; color: white; }
button:focus-visible { border-color: #ef9932; border-width: 2px; }
```

## NavigationEvent and guards

Keep the connection returned by `pages->events.subscribe<NavigationEvent>`
or use `on:ladybyte::ui::NavigationEvent` on NavigationScope. Inspect
`request`, `operation`, `from`, `to`, `parameters`, `options`, `phase` and
`reason`. Call `cancel()` only during Requested. Then the outgoing leave
guard, controller guard and incoming enter guard run in order. Each receives
the nullable current entry and candidate. An empty decision allows,
a reason rejects and a redirect retries the guards. Guards are synchronous.

Normal delivery follows Requested, Started, Deactivated if applicable,
HistoryChanged, Changed, Activated and Completed. A rejection terminates
with Cancelled and an error with Failed. A busy controller rejects a nested
call before assigning a request ID. Schedule follow-up work after delivery.
Keep listeners nonthrowing. Dispatcher exceptions propagate and interrupt
delivery. Activation describes logical selection before widget mounting.

## NavigationOptions and transitions

`restoreFocus` overrides the controller default per call. Set
`forwardTransition` and `backwardTransition` or pass a transition and duration
to `open`. A non-None transition adds TransitionStarted before deactivation
and TransitionCompleted before Completed. The optional `present` function
can wrap a newly created description. Without a driver all presets commit
immediately. Duration is metadata. There is no timed visual interpolation,
outgoing layer or interruption protocol.

## Focus and input

Use [FocusManager](api:ui::FocusManager) for all transfers. Its `move`
accepts Next, Previous, First, Last and four physical directions. Enable
arrow keys with `setDirectionalNavigation(true)`. The default spatial cost
is squared center distance plus four times squared perpendicular edge gap.
Equal costs retain tab order. `spatialCost` replaces scoring. A group uses
the existing [FocusScope](FocusManager.md) containment, trap and wrap flags.

Use `focusLeft`, `focusRight`, `focusUp`, `focusDown`, `focusNext` and
`focusPrevious` with stable IDs. Missing targets fall back to normal
traversal unless `stopAtMissingNeighbor` is set. `typeAhead` enables
ASCII prefix selection with repeated-letter cycling in a FocusScope.
The default timeout is 750 ms. `focusById` selects an eligible tab stop.
The focus manager's `keyMapping` replaces its default key mapping.

A NavigationRegion handles unconsumed Escape and Alt+Left for Back, and
Alt+Right for Forward. An unavailable direction bubbles to a parent.
Escape follows existing popup dismissal first. The controller's `shortcut`
runs before its history mapping. Override `keyMapping` for Back and Forward.
An active modal limits input to its subtree. Focus restoration uses a saved
ID, then normal scope entry. Give scroll containers unique IDs for offset
restoration at arrangement. Focus reveal can adjust offsets afterward. Use `focusManager().scrollMargin`
for a logical inset around focused items. Call `item.scrollIntoView(8)` to
reveal a selection independently of focus.

See [structural components](NavigationComponents.md) and the
[navigation cookbook](../../cookbook/Navigation.md).
