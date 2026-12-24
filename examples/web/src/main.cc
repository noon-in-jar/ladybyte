#include <ladybyte/ui/declarative.h>

ladybyte::ui::declarative::Description application();

#ifdef __EMSCRIPTEN__
  #include <emscripten.h>

extern "C" EMSCRIPTEN_KEEPALIVE void restart() {
  ladybyte::ui::declarative::setContent(withStyles(application(), {"app://web.css"}, {}));
}

int main() {
  restart();
}
#else
  #include <ladybyte/application.h>
  #include <ladybyte/assets.h>

  #include <SDL3/SDL_filesystem.h>

  #include <iostream>

int main(int argc, char** argv) try {
  using namespace ladybyte;
  resources::ResourceManager manager;
  application::Application app;
  assets::registerLoaders(manager);
  manager.initialize(resources::embeddedResources(),
    std::filesystem::path(SDL_GetBasePath()) / "resources");
  auto window = app.createWindow();
  if (!window) {
    throw std::runtime_error(window.error());
  }
  auto& context = (*window)->ui();
  assets::bindStyles(context, manager);
  context.attachStyleSheet("app://base.css");
  ui::declarative::setContent(context, ::application());
  if (argc == 2 && std::string_view(argv[1]) == "--smoke") {
    return (*window)->renderIfNeeded() ? 0 : 1;
  }
  return app.run() ? 0 : 1;
} catch (const std::exception& e) {

  std::cerr << e.what() << std::endl;
  return 1;
}
#endif
