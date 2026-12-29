#ifdef __EMSCRIPTEN__
#include "application.h"
#include <ladybyte/ui/startup.h>

int main() {
  ladybyte::startup::reportIndeterminate("Opening application…");
  static ladybyte::ui::Context context;
  @NAMESPACE@::mountApplication(context);
}
#else
#include <ladybyte/application.h>
#include <ladybyte/application/splash.h>
#include <ladybyte/splash_config.h>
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
  auto createHost=[&] {
    auto window=app.createWindow();
    if(!window)throw std::runtime_error(window.error());
    return *window;
  };
  const bool smoke=argc==2&&std::string_view(argv[1])=="--smoke";
  application::WindowUiHost* host=nullptr;
  std::unique_ptr<application::SplashScreen> splash;
  if(project::splash::enabled) {
    const auto& bg=project::splash::background;
    const auto& fg=project::splash::foreground;
    splash=std::make_unique<application::SplashScreen>(app,application::SplashOptions{
      {bg[0],bg[1],bg[2]},{fg[0],fg[1],fg[2]},project::splash::image,project::splash::progress});
    startup::reportIndeterminate("Preparing resources…");
  }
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
  if(splash) {
    startup::reportIndeterminate("Opening application…");
    host=&splash->prepareWindow();
  } else host=createHost();
  auto& context = host->ui();
  @NAMESPACE@::initializeStyles(context, manager);
  if(splash) {
    auto result=host->renderIfNeeded();
    if(!result)throw std::runtime_error(result.error());
    splash->finish();
    splash.reset();
  }
  if (smoke) {
    auto result = host->renderIfNeeded();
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
