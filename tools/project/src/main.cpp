#ifdef __EMSCRIPTEN__
#include <ladybyte/ui/declarative.h>

namespace @NAMESPACE@ {
  ladybyte::ui::declarative::Description content();
}

int main() {
  ladybyte::ui::declarative::setContent(@NAMESPACE@::content());
}
#else
#include <ladybyte/application.h>
#include <ladybyte/assets.h>
#include <ladybyte/project.h>

#ifdef __ANDROID__
#include <SDL3/SDL_main.h>
#endif

#include <iostream>

#include "application.h"

int main(int argc, char** argv) try {
  using namespace ladybyte;
  resources::ResourceManager manager;
  application::Application app;
  assets::registerLoaders(manager);
  auto bundle = resources::embeddedResources();
  auto directory = assets::applicationResourceDirectory(bundle);
  bool loose = project::loose && bundle.useLooseFiles(directory);
  auto cache = platform::files::cacheDirectory(project::id);
  if (!cache) {
    throw std::runtime_error(cache.error().message);
  }
  if (auto result = cache->createDirectories(); !result) {
    throw std::runtime_error(result.error().message);
  }
  manager.extractionRoot("cache://", cache->path());
  manager.initialize(std::move(bundle), directory);
  auto window = app.createWindow();
  if (!window) {
    throw std::runtime_error(window.error());
  }
  auto& context = (*window)->ui();
  @NAMESPACE@::initializeStyles(context, manager);
  if (argc == 2 && std::string_view(argv[1]) == "--smoke") {
    auto result = (*window)->renderIfNeeded();
    if (!result) {
      throw std::runtime_error(result.error());
    }
    std::cout << (loose ? "loose" : "packaged") << '\n';
    return 0;
  }
  // This single window owns the only UI context until the event loop exits.
  std::function<void()> poll = [&] {
    try {
      std::array contexts{&context};
      assets::pollStyles(manager, contexts);
    } catch (const std::exception& e) {
      std::cerr << e.what() << '\n';
    }
    app.scheduleAfter(std::chrono::milliseconds(250), poll);
  };
  if (loose && project::reload) {
    poll();
  }
  auto result = app.run();
  if (!result) {
    throw std::runtime_error(result.error());
  }
  return 0;
} catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 1;
}
#endif
