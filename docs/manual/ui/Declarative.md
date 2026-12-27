# Declarative UI

Include `<ladybyte/ui/declarative.h>` and link `ladybyte::ui`. The optional
header describes a retained widget tree. Native uses the existing
[Context](Context.md), [Panel](Panel.md), events, layout and drawing; Web,
UIKit and AppKit share a portable retained widget implementation and the same
reactive State API. UIKit implements Panel, Toolbar, Label, Button, Image,
CheckBox, RadioButton, Switch, TextInput, TextArea, Slider, ProgressBar,
SpinBox, Separator, ComboBox and Select. UIKit supports [basic CSS](Styles.md#uikit-css-foundation); device
validation remains pending. The opt-in macOS AppKit backend supports text editors, dropdowns, numeric SpinBox and the core
widgets listed in [Controls](Controls.md), uses real Apple controls and the
same reactive state, and fails clearly for widgets it has not implemented.
Work on the UI thread. A component needs no window or renderer.

```cpp
#include <ladybyte/ui/declarative.h>

using namespace ladybyte;
using namespace ui::declarative;

void show(ui::Context& context) {
  setContent(context, Panel(Toolbar(Button("Save")), Label("Ready").expand()));
}
```

The context-bound mount, `setContent(context, description)`,
`mount<Component>(context, ...)` and `unmount(context)` are supported
by SDL native, Web, UIKit and AppKit. Web also retains its context-free overloads.
The portable implementation has one active root; destroying its owning
Context unmounts it. See [Web](../application/Web.md) and
[iOS applications](../application/Projects.md) for supported widgets;
the example above uses shared widgets. References,
custom native setters, focus and native CSS sections below describe
the SDL backend unless otherwise stated.

## Building descriptions

See [semantic elements](SemanticElements.md) for the new container factories and the current LBX compiler limitations.

See the [form control index](Controls.md) for every native control and its
Web and UIKit availability. Pages include imperative usage, declarative C++ and LBX.

A [Description](api:ui::declarative::Description) is a move-only recipe.
Factories return a typed [Builder](api:ui::declarative::Builder). Chain
its setters on temporaries or move a named builder into the next call.
Strings passed to text and CSS helpers are copied. Supply owned values and
safe captures to custom setters, constructors, handlers and bindings.

- `Panel(...)` stacks children vertically. `Toolbar(...)` uses native
  horizontal spacing. Both flatten `If(condition, factory)` and
  `ForEach(range, mapper)` in place. A false condition skips the factory.
  The mapper runs immediately once per item. Capture values needed later
  by value, especially IDs from a changing collection.
- `Label()` leaves text unmanaged. `Label(text)`, `Button(text)` and
  `.text(value)` manage it. Use `.visible(false)` to retain a hidden
  subtree, or omit it to release its resources. Hiding or disabling a
  widget clears applicable input targets.
- `.box(box)` sets constraints, margins, expansion and alignment.
  `.expand()` supplies a default box with expansion enabled.
  `.id(name)`, repeated `.addClass(name)` and `.css(declarations)` use
  [UI styles](Styles.md). An ID has no effect on sibling matching.
- `MenuBar(Menu(title, MenuItem(label), Separator(), ...), ...)` describes
  [native menus](MenuBar.md). Use `.onInvoked(callback)` on a command.
  Normal, checkable and radio items are supported. Changing a title,
  label, item type or menu structure closes popups and rebuilds the menu
  model. Otherwise the native items retain checked state. For submenus
  and shortcut configuration use the imperative menu API.
- `Element<T>()` constructs a default-constructible widget derived from
  `ui::Element`. Only panels accept child descriptions. Use
  `.property<&Meter::setValue>(value, 0)` for a custom integer setter.
  Values must be copyable and equality comparable. The second value is
  applied when the setter disappears. Use the same setter and value type
  consistently. A duplicate setter throws `std::invalid_argument`.

## Responsive components

Read [viewport metrics](Context.md#responsive-viewport-and-safe-areas) **inside**
the retained component's render function. That read is reactive, so rotation,
window resizing or changing system insets refresh the component without losing
its state. Use the same LBX component on SDL, Web, UIKit and AppKit:

```cpp
struct Responsive {
  ladybyte::ui::Context* context;
  auto render() {
    namespace u = ladybyte::ui;
    using namespace ladybyte::ui::declarative;
    const auto viewport = context->viewportMetrics();
    const auto axis = viewport.contentSize().width >= 600
      ? u::Orientation::Horizontal : u::Orientation::Vertical;
    return <Panel orientation={axis} css="gap:8px">
      <Button key="one">First</Button>
      <Button key="two">Second</Button>
    </Panel>;
  }
};
```

Mount with `ladybyte::ui::declarative::mount<Responsive>(context, &context)`
after the host has created its Context. For Web, retain that Context for the
lifetime of the application (including when mounting from `main`). A read
outside a retained render is a one-time snapshot. `orientation={axis}`
changes an existing panel rather than replacing it, retaining its children
and their state. The browser's normal CSS media rules continue to work on Web;
native CSS media-query parity is separate.

## Components and scheduling

A stateless function returns a description. A stateful class provides
`render()` returning one description. Use `mount<Editor>(context, args...)`
at the root or `Component<Editor>(args...).key("editor")` among children.
Each mounted [Component](api:ui::declarative::Component) owns its instance
until removal. It adds no widget or layout box. Constructor inputs are
copied and used only on first mount. Pass shared state for changing inputs
or change the key to create a fresh instance.

Copies of [State](api:ui::declarative::State) share storage. `get()` borrows
the value and records a dependency during rendering or binding evaluation.
Each evaluation replaces its previous reads, including conditional reads.
`set(value)` marks current readers for update. Equal comparable values
are skipped. Keep render functions and binding expressions free of side
effects. Write state from handlers, timers or your game loop.

`setContent`, `mount` and `unmount` normally apply immediately. During
synchronous event delivery they leave the latest root request pending.
State changes always wait for an update. Multiple writes before that point
produce one evaluation per affected reader with the latest values.
[WindowUiHost](../application/WindowUiHost.md) updates before checking
for redraw. In an independent host call `context.update()` after dispatch
and before testing dirty flags, layout or painting. Nested updates and
updates inside synchronous dispatch defer work. No background thread or
automatic game loop is started.

## Matching and ownership

The context owns the root. Panels own their children. Start with an empty
context or one already managed by this layer. Existing imperative roots
are protected by a logic error. Keep using `createElement<T>()` on
imperative trees. Change managed child structure through descriptions.
External `setRoot` releases the driver. `unmount(context)` clears managed
content and permits imperative creation again.

A sibling key is local to one parent. Numeric keys use decimal strings.
Duplicate keys throw `std::invalid_argument` when constructing the parent.
Unkeyed nodes match by absolute index after flattening. A different key
or concrete type replaces the node. Moving a keyed child within its panel
preserves the widget, focus, capture and internal state. Key siblings
that should survive insertions before them. If a render or setter throws
during an update, the driver clears the partially updated tree and
propagates the error. A subsequent mount can start fresh.

## Handlers, references and bindings

`.on<ui::Clicked>(callback)` uses `Button::clicked`. Other event filters
use `Element::events`. For a custom dispatcher use
`.on<Changed>(&Meter::changed, callback)`. Reconciliation disconnects the
previous listeners and installs the latest captures. The mounted record
releases connections before destroying the component. Keep outside
objects captured by reference alive until then.

Attach one [ElementRef](api:ui::declarative::ElementRef) per widget with
`.ref(handle)`. Copies share the slot. `get()` returns a borrowed pointer
or null before mount, after detachment and after destruction. Use a
distinct handle per live target and recheck it before use. An imperative
edit persists across equal declarations. A changed declaration or binding
output takes precedence. Removing a property restores its fallback.
Built-in fallbacks are empty text, classes, ID and CSS, a default box,
and true for visibility and enabled state.

`.bindText(state, formatter)` updates text directly. For other setters
use `.bind<&Meter::setValue>([health] { return health.get(); }, 0)`.
The binding tracks reads separately from its component and skips equal
outputs. Removing the binding drops its subscriptions. The ordinary
setter still controls layout and paint invalidation.

See the [desktop and game recipes](../../cookbook/Declarative.md).

## Keyboard focus

See [focus management](FocusManager.md) for the shared builder properties,
typed events, references and scope policies. The [LBX recipe](../../cookbook/Focus.md)
mounts a nested scope and restores focus on removal.
