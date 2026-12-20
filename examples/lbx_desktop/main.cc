#include <ladybyte/application.h>

#include <iostream>

#include "editor.lbxh"
#include "style.h"

int main(int argc, char** argv) {
  ladybyte::application::Application app;
  auto window = app.createWindow();
  if (!window) {
    std::cerr << window.error() << '\n';
    return 1;
  }
  auto& context = (*window)->ui();
  context.setStyleSheet(editorCss);
  ladybyte::ui::declarative::mount<editor::Editor>(context);
  if (argc == 2 && std::string_view(argv[1]) == "--smoke") {
    return (*window)->renderIfNeeded() ? 0 : 1;
  }
  if (auto result = app.run(); !result) {
    std::cerr << result.error() << '\n';
    return 1;
  }
}
