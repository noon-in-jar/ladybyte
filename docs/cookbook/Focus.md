# Navigate nested focus scopes with LBX

This example opens an in-place confirmation group. The outer scope keeps
Tab inside the settings area. The inner scope temporarily traps focus
until the user chooses Confirm or Cancel. Both actions dismiss the group
without writing any data.

With LBX and the application module enabled, put the following in a
directory added by your project after Ladybyte.

```cmake
add_executable(focus-demo)
lbx_add_sources(focus-demo PROFILE ladybyte focus.lbx)
target_link_libraries(focus-demo PRIVATE ladybyte::application ladybyte::ui_declarative)
```

Save this translation unit as `focus.lbx`.

```cpp
#include <ladybyte/application.h>
#include <ladybyte/ui/declarative.h>

namespace ui = ladybyte::ui;
namespace d = ladybyte::ui::declarative;

struct Settings {
  d::State<bool> confirming{false};
  d::ElementRef<ui::Button> save;

  auto render() {
    using namespace ladybyte::ui::declarative;
    return <FocusScope contain wrap>
      <Button autoFocus onClick={[this] {
        if (auto* button = save.get()) button->requestFocus();
      }}>Jump to Save</Button>
      <Button ref={save} focusable tabIndex={0}
        onClick={[this] { confirming.set(true); }}>Save</Button>
      {If(confirming.get(), [this] {
        auto dismiss = [this] { confirming.set(false); };
        return <FocusScope trap restoreFocus>
          <Panel>
            <Label>Save these settings?</Label>
            <Button autoFocus onClick={dismiss}>Confirm</Button>
            <Button onClick={dismiss}>Cancel</Button>
          </Panel>
        </FocusScope>;
      })}
    </FocusScope>;
  }
};

int main() {
  ladybyte::application::Application app;
  auto window = app.createWindow();
  if (!window) return 1;
  auto& tree = (*window)->ui();
  tree.setStyleSheet("button:focus-visible {border-width: 3px}");
  d::mount<Settings>(tree);
  return app.run() ? 0 : 1;
}
```

Build and run `focus-demo`. Press Enter to jump to Save through the
reference. Press Enter again to mount the inner scope. Confirm gets
focus after the handlers and references are installed. Tab and Shift+Tab
cycle between Confirm and Cancel. Press Space on Cancel. The next update
removes the inner scope and returns focus to the retained Save button.

A focus trap controls keyboard focus. For pointer blocking and modal
shortcut handling, see [overlays](../manual/ui/Overlay.md). See
[focus management](../manual/ui/FocusManager.md) for individual policies.
