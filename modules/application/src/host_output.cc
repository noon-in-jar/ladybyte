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
#elif defined(__APPLE__) && TARGET_OS_IOS
    const auto* driver=SDL_GetCurrentVideoDriver();
    if(window&&driver&&std::string_view(driver)=="uikit")
      output=uiKitOutputIdentity(window);
#else
    // No trustworthy per-output depth provider on Linux or Android.
    // SDL display modes describe an application pixel format, Android
    // Display.getPixelFormat() is fixed RGBA_8888, and X11 visuals, Wayland
    // buffer formats do not establish monitor depth.
    // Deliberately clear rather than sample the synthetic format or return 0.
    (void)window;
#endif
    sampler.refresh(context,WindowOutputSampler::Clock::now(),output,[&](OutputIdentity key) {
#if defined(_WIN32)
      return readWindowsOutputCapabilities(key);
#elif defined(__APPLE__) && TARGET_OS_OSX
      return readMacOutputCapabilities(window,key);
#elif defined(__APPLE__) && TARGET_OS_IOS
      return readUIKitOutputCapabilities(window,key);
#else
      (void)key;return css::MediaOutputCapabilities{};
#endif
    });
  }
}
