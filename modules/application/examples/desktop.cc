#include <ladybyte/application.h>

#include <iostream>

int main() {
  using namespace ladybyte;
  application::Application app;
  auto window = app.createWindow();
  if (!window) {
    std::cerr << window.error() << '\n';
    return 1;
  }
  auto root = std::make_unique<ui::Panel>();
  auto toolbar = std::make_unique<ui::Toolbar>();
  auto panel = std::make_unique<ui::Panel>();
  panel->setPadding({20, 20, 20, 20});
  panel->setBox({.expand = true});
  auto label = std::make_unique<ui::Label>("Hello, Ladybyte!");
  std::vector<core::EventConnection> connections;
  for (auto name : {"File", "Edit", "View"}) {
    auto button = std::make_unique<ui::Button>(name);
    connections.push_back(
      button->clicked.subscribe<ui::Clicked>([name, target = label.get()](const auto&) {
        target->setText(std::string(name) + " — Hello, Ladybyte!  سلام");
      }));
    toolbar->add(std::move(button));
  }
  panel->add(std::move(label));
  root->add(std::move(toolbar));
  root->add(std::move(panel));
  (*window)->ui().setRoot(std::move(root));
  if (auto result = app.run(); !result) {
    std::cerr << result.error() << '\n';
    return 1;
  }
}
