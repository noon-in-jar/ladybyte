# Build menus, dialogs and a color picker with overlays

Use one [Context](../manual/ui/Context.md) per window. The C++ snippets
assume `using namespace ladybyte;`, a context named `tree` and its root
panel named `root`. Keep subscriptions alive in the owning view.

## Anchor a dropdown menu

```cpp
auto& trigger = root.createElement<ui::Button>("Actions");
auto& menu = root.createElement<ui::Popup>();
menu.setAnchor([&trigger] { return &trigger; });
menu.setMatchWidth(true);
menu.setOffset({0, 4});
menu.setFocusOnOpen(true);
auto& rename = menu.createElement<ui::Button>("Rename");
auto show = trigger.clicked.subscribe<ui::Clicked>(
  [&](const auto&) { menu.setOpen(true); });
auto select = rename.clicked.subscribe<ui::Clicked>(
  [&](const auto&) { menu.dismiss(ui::DismissReason::Selection); });
```

Here the trigger lives as long as the menu. For removable anchors use
an ElementRef and return its current pointer. Use [MenuBar](../manual/ui/MenuBar.md)
for command shortcuts, checkable items and submenus.

## Open a context menu at the pointer

This example uses a pointer press on a dedicated surface. The UI Input
event does not distinguish mouse buttons. For a secondary-click command,
call the same positioning code from your host's button handler.

```cpp
auto& surface = root.createElement<ui::Panel>();
surface.setCss("height: 120px");
auto& commands = root.createElement<ui::Popup>();
commands.setPlacement(ui::Placement::Absolute);
commands.createElement<ui::Button>("Paste");
auto position = surface.events.subscribe<ui::PointerDown>(
  [&](const auto& event) {
    commands.setAnchorRect({event.position.x, event.position.y, 0, 0});
    commands.setOpen(true);
  });
```

## Nest a popup

Add this to the dropdown above. Escape closes the child first. A press
outside the child is consumed, so the same press cannot select Rename.

```cpp
auto& more = menu.createElement<ui::Button>("More");
auto& child = menu.createElement<ui::Popup>();
child.setAnchor([&more] { return &more; });
child.setPlacement(ui::Placement::Right);
child.setFallbacks({ui::Placement::Left, ui::Placement::Bottom});
child.setFocusOnOpen(true);
child.createElement<ui::Button>("Duplicate");
auto expand = more.clicked.subscribe<ui::Clicked>(
  [&](const auto&) { child.setOpen(true); });
```

## Ask for confirmation in a custom modal dialog

```cpp
auto& confirm = root.createElement<ui::Dialog>();
confirm.setModal(true);
confirm.setCss("width: 240px; padding: 12px; background: white");
confirm.createElement<ui::Label>("Keep these changes?");
auto& keep = confirm.createElement<ui::Button>("Keep");
auto choose = keep.clicked.subscribe<ui::Clicked>(
  [&](const auto&) { confirm.finish(1); });
auto result = confirm.events.subscribe<ui::Closed>(
  [&](const auto&) {
    if (confirm.result() == 1) trigger.setText("Saved");
  });
confirm.setOpen(true);
```

Here `trigger` is the button from the dropdown. Escape closes the dialog
without a result. Put any related popups inside the dialog's logical tree.

## Keep a nonmodal inspector open

```cpp
auto& inspector = root.createElement<ui::Dialog>();
inspector.setFocusOnOpen(false);
inspector.setPlacement(ui::Placement::Absolute);
inspector.setAnchorRect({180, 40, 0, 0});
inspector.createElement<ui::Label>("Inspector");
inspector.setOpen(true);
```

The inspector allows interaction with the document. Use
`inspector.bringToFront()` when its tool is selected again.

## Show a tooltip

```cpp
using namespace std::chrono_literals;
auto& tip = root.createElement<ui::Tooltip>();
tip.setDelay(350ms);
tip.createElement<ui::Button>("Undo");
auto& hint = tip.createElement<ui::TooltipContent>();
hint.createElement<ui::Label>("Ctrl + Z");
```

Use a host with scheduling support or set the delay to zero.

## Route floating notifications to a named destination

```cpp
tree.registerDestination("popups", {.order = 10});
tree.registerDestination("notifications", {.order = 20, .interactive = false});
auto& toast = root.createElement<ui::Portal>();
toast.setDestination("notifications");
toast.setAnchorRect({16, 16, 0, 0});
toast.createElement<ui::Label>("Export complete");
```

Hide with `toast.setVisible(false)`. Removing the destination restores
default routing. Set `toast.setInteractive(false)` as well if a notification
should stay passive even when its destination is unavailable.

## Reuse an LBX popover and ColorPicker

Put these definitions in an LBX header. Popover accepts arbitrary children
and shared open state. ColorPicker passes two swatches and publishes a CSS
hex string. Each instance needs its own open state. The label reads the
selection through a binding, so the picker stays mounted.

```cpp

namespace sample {
  using namespace ladybyte::ui::declarative;

  struct PopoverProps {
    std::string title;
    State<bool> open;
  };

  inline auto Popover(PopoverProps props, auto... children) {
    ElementRef<ladybyte::ui::Button> trigger;
    auto open = props.open;
    return <Panel>
      <Button ref={trigger} text={props.title}
        onClick={[open] { open.set(true); }} />
      <Popup anchor={trigger} bind:open={open} destination="popups"
        focusOnOpen matchWidth viewportPadding={4.f}
        offset={ladybyte::ui::Vec2{0, 4}}>
        {Fragment(std::move(children)...)}
      </Popup>
    </Panel>;
  }

  struct ColorPickerProps {
    State<std::string> color;
    State<bool> open;
  };

  inline auto ColorPicker(ColorPickerProps props) {
    auto pick = [props](std::string value) {
      props.color.set(std::move(value));
      props.open.set(false);
    };
    return <sample::Popover title="Color" open={props.open}>
      <Button css="background: #ee8866"
        onClick={[pick] { pick("#ee8866"); }}>Coral</Button>
      <Button css="background: #77bbdd"
        onClick={[pick] { pick("#77bbdd"); }}>Sky</Button>
    </sample::Popover>;
  }

  inline auto Palette(State<std::string> color, State<bool> open) {
    return <Panel>
      <sample::ColorPicker color={color} open={open} />
      <Label bind:text={color} />
    </Panel>;
  }
}
```

Mount from C++ after including the generated header.

```cpp
ui::declarative::State<std::string> color{"#000000"};
ui::declarative::State<bool> open{false};
ui::Context palette;
palette.resize({240, 180});
ui::declarative::setContent(palette, sample::Palette(color, open));
```

When manually dispatching input, call `palette.update()` after the event
to apply binding changes. The application host already does this.
