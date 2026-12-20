#include <ladybyte/application.h>
#include <ladybyte/ui/menu/menu_bar.h>

#include <iostream>

int main() {
  using namespace ladybyte;
  application::Application app;
  auto window = app.createWindow();
  if (!window) {
    std::cerr << window.error() << '\n';
    return 1;
  }
  auto& root = (*window)->createElement<ui::Panel>();
  auto& bar = root.createElement<ui::MenuBar>();
  auto& toolbar = root.createElement<ui::Toolbar>();
  auto& panel = root.createElement<ui::Panel>();
  panel.setCss("padding: 20px; overflow: auto");
  panel.setBox({.expand = true});
  auto& label = panel.createElement<ui::Label>("Hello, Ladybyte!");

  auto& show = bar.addMenu("View").addItem("Show toolbar", ui::MenuItemType::Checkable);
  show.setChecked(true);
  show.setShortcut(ui::Shortcut{'t', {.ctrl = true}});
  auto toggle = show.invoked.subscribe<ui::MenuInvoked>([&toolbar](const ui::MenuInvoked& event) {
    toolbar.setVisible(event.item.checked());
  });

  std::vector<core::EventConnection> connections;
  for (auto name : {"File", "Edit", "View"}) {
    auto& button = toolbar.createElement<ui::Button>(name);
    connections.push_back(button.clicked.subscribe<ui::Clicked>([name, &label](const auto&) {
      label.setText(std::string(name) + " — Hello, Ladybyte!  سلام");
    }));
  }
  if (auto result = app.run(); !result) {
    std::cerr << result.error() << '\n';
    return 1;
  }
}
