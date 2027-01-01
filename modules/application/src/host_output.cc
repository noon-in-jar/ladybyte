#include "host_output.h"
#include <string_view>

namespace ladybyte::application::detail {
  void refreshWindowOutput(WindowOutputSampler& sampler,ui::Context& context,SDL_Window* window) {
    OutputIdentity output=0;
#if defined(_WIN32)
    const auto* driver=SDL_GetCurrentVideoDriver();
    if(window&&driver&&std::string_view(driver)=="windows")
      output=windowsOutputIdentity(window);
#elif defined(__APPLE__) && TARGET_OS_OSX
    const auto* driver=SDL_GetCurrentVideoDriver();
    if(window&&driver&&std::string_view(driver)=="cocoa")
      output=macOutputIdentity(window);
#else
    (void)window;
#endif
    sampler.refresh(context,WindowOutputSampler::Clock::now(),output,[&](OutputIdentity key) {
#if defined(_WIN32)
      return readWindowsOutputCapabilities(key);
#elif defined(__APPLE__) && TARGET_OS_OSX
      return readMacOutputCapabilities(window,key);
#else
      (void)key;return css::MediaOutputCapabilities{};
#endif
    });
  }
}
