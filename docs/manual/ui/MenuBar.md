# MenuBar

A [MenuBar](api:ui::MenuBar) owns its menus and commands. Add it above the
content in a vertical [Panel](Panel.md). A click and a keyboard shortcut
both publish [MenuInvoked](api:ui::MenuInvoked) through the same item's
`invoked` dispatcher, so one listener handles both.

MenuBar remains a custom-drawn element. It uses toolbar theme defaults and is excluded from [CSS](Styles.md).

## Example

The grid starts off. This example simulates Ctrl+G with the menu closed.
In a window, clicking **View** and then **Grid** updates the same label.

```cpp
#include <ladybyte/ui/menu/menu_bar.h>

int main() {
  using namespace ladybyte;
  ui::Context tree;
  auto& root = tree.createElement<ui::Panel>();
  auto& bar = root.createElement<ui::MenuBar>();
  auto& view = bar.addMenu("View");
  auto& grid = view.addItem("Grid", ui::MenuItemType::Checkable);
  grid.setShortcut(ui::Shortcut{'g', {.ctrl = true}});
  view.addSeparator();
  auto& zoom = view.addSubmenu("Zoom");
  zoom.addItem("100%", ui::MenuItemType::Radio).setChecked(true);
  zoom.addItem("200%", ui::MenuItemType::Radio);

  auto& label = root.createElement<ui::Label>("Grid off");
  auto connection = grid.invoked.subscribe<ui::MenuInvoked>(
    [&label](const ui::MenuInvoked& event) {
      label.setText(event.item.checked() ? "Grid on" : "Grid off");
    });

  tree.resize({640, 480});
  tree.dispatchEvent(ui::Input{ui::Action::KeyDown, {}, 'g', false, {.ctrl = true}});
  return grid.checked() ? 0 : 1;
}
```

For a visible window, create the panel on the [window host](../application/WindowUiHost.md)
as in the [desktop recipe](../../cookbook/Desktop.md). Keep the connection alive
through the event loop and the label alive while the listener can run.

## Declarative C++ and LBX

The native builder accepts menu descriptions instead of child widgets.
For example, `MenuBar(Menu("File", MenuItem("Save").onInvoked(save)))`.
Within an LBX component:

```cpp
inline auto FileMenu(std::function<void(const ladybyte::ui::MenuInvoked&)> save) {
  return <MenuBar>
    <Menu title="File">
      <MenuItem label="Save" onInvoked={save} />
      <Separator />
      <MenuItem label="Close" />
    </Menu>
  </MenuBar>;
}
```

Use the imperative menu API for submenus and shortcuts. Matching menu
titles, item labels and types retain state; changing the structure
rebuilds the menu. MenuBar and its menu descriptions are native-only.

## Menu items

Each [Menu](api:ui::Menu) returns borrowed references to its entries.
They remain valid for the lifetime of the bar. Choose a
[MenuItemType](api:ui::MenuItemType) when adding a command.

| Type | How to add it | Behavior |
| --- | --- | --- |
| Normal | `file.addItem("Save")` | Invokes a command without changing selection. |
| Checkable | `view.addItem("Grid", ui::MenuItemType::Checkable)` | Toggles independently. |
| Radio | `zoom.addItem("100%", ui::MenuItemType::Radio)` | Selects this item and clears every other radio item in this menu, even across separators. |
| Separator | `view.addSeparator()` | Draws a divider that cannot be activated. |
| Submenu | `view.addSubmenu("Zoom")` | Returns a nested menu that opens on hover. |

Use [MenuItem](api:ui::MenuItem) methods to change state. Calling
`setChecked` directly updates selection without publishing an event. It
throws `std::logic_error` for types other than Checkable and Radio.
Passing Submenu to `addItem` throws `std::invalid_argument`.

Use `grid.setEnabled(false)` to disable a command or
`zoom.entry()->setEnabled(false)` to disable a submenu and its shortcuts.
Top-level menus return null from `entry()`.

## Shortcuts and input

A [Shortcut](api:ui::Shortcut) matches the layout key code and all four
[Modifiers](api:ui::Modifiers) flags (Ctrl, Shift, Alt and Meta). The window
host combines left and right keys and ignores lock keys. Supply a third
argument to override the complete display label, for example
`ui::Shortcut{32, {.ctrl = true}, "Ctrl+Space"}`. Clear a binding with
`grid.setShortcut(std::nullopt)`. A zero key or a binding on a separator
or submenu throws `std::invalid_argument`.

[Context](Context.md) checks shortcuts before delivering key down to the
focused widget. The first enabled match in depth-first tree order wins.
Hidden or disabled ancestors exclude their descendants. Matching repeats
are consumed without invoking the command again.

## Behavior and constraints

Click a title to open it. Move across titles to switch menus. Press and
release over the same enabled command to activate it. Escape, an outside
click or focus loss closes the menu. Popups draw above sibling widgets.
Keep menus within the viewport because popups do not scroll. Arrow-key
navigation is unavailable.

Activation closes the popup and updates selection before listeners run
synchronously on the UI thread. Defer tree removal and root replacement
until input dispatch returns.

### Large popup menus

Native menu entries retain their original identity, callbacks and checked state.
The popup is clipped to the available viewport and can be scrolled with the
wheel. A prefix index handles variable row heights (including separators);
only visible rows receive retained text layouts. Off-screen rows are not
arranged individually or painted. Closed submenus are measured on demand.
Exact initial sizing measures the labels once for each changed list or font.

ComboBox/Select and MenuBar reuse the same internal row viewport and recycling
mechanism. This is a foundation for future virtualized lists, trees and tables,
not a new public list widget or a replacement for the browser's native picker.
