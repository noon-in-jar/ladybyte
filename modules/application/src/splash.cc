#include <ladybyte/application/splash.h>
#include <SDL3/SDL.h>
#include <string_view>

namespace ladybyte::application {
  namespace detail {
#ifdef LB_NATIVE_STARTUP
    std::unique_ptr<NativeStartupSurface> platformStartupSurface(const SplashOptions&);
#endif
  }

  std::unique_ptr<NativeStartupSurface> tryNativeSplash(const SplashOptions& options) {
    // An explicitly headless host must not open a second graphical window.
    if(auto* driver=SDL_GetHint(SDL_HINT_VIDEO_DRIVER);driver&&std::string_view(driver)=="dummy")return {};
#ifdef LB_NATIVE_STARTUP
    try {return detail::platformStartupSurface(options);}
    catch(const std::exception&) {return {};}
#else
    return {};
#endif
  }
}
