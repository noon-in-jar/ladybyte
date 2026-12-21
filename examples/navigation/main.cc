#include <ladybyte/application.h>

#include "style.h"

void show(ladybyte::application::WindowUiHost&);

int main(int argc, char** argv) {
  ladybyte::application::Application app;
  auto window = app.createWindow();
  if (!window) {
    return 1;
  }
  auto& host = **window;
  host.ui().setStyleSheet(navigationCss);
  host.ui().focusManager().setDirectionalNavigation(true);
  show(host);
  app.setGamepadTarget(host.id());
  if (argc == 2 && std::string_view(argv[1]) == "--smoke") {
    return host.renderIfNeeded() ? 0 : 1;
  }
  return app.run() ? 0 : 1;
}
