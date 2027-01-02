#include "host_output.h"
#include <string_view>
#if defined(__linux__) && !defined(__ANDROID__)
#include "host_output_x11.h"
#endif

namespace ladybyte::application::detail {
  namespace {
#if defined(__linux__) && !defined(__ANDROID__)
    OutputIdentity linuxOutputIdentity(SDL_Window* window,SDL_DisplayID observed) noexcept {
      const auto* driver=SDL_GetCurrentVideoDriver();
      if(!window||!driver)return 0;
      const auto flags=SDL_GetWindowFlags(window);
      if((flags&(SDL_WINDOW_HIDDEN|SDL_WINDOW_MINIMIZED)))return 0;
      const auto properties=SDL_GetWindowProperties(window);
      if(!properties)return 0;
      LinuxDisplayBackend backend=LinuxDisplayBackend::Unknown;
      bool native=false;
      if(std::string_view(driver)=="x11") {
        backend=LinuxDisplayBackend::X11;
        native=SDL_GetPointerProperty(properties,SDL_PROP_WINDOW_X11_DISPLAY_POINTER,nullptr)&&
          SDL_GetNumberProperty(properties,SDL_PROP_WINDOW_X11_WINDOW_NUMBER,0)>0;
      } else if(std::string_view(driver)=="wayland") {
        backend=LinuxDisplayBackend::Wayland;
        native=SDL_GetPointerProperty(properties,SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER,nullptr)&&
          SDL_GetPointerProperty(properties,SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER,nullptr);
      }
      if(!native)return 0;
      const auto display=SDL_GetDisplayForWindow(window);
      SDL_Rect bounds{},frame{};
      const bool valid=display&&SDL_GetDisplayBounds(display,&bounds)&&bounds.w>0&&bounds.h>0;
      // X11 exposes real global coordinates. Wayland synthesizes window
      // coordinates, so require a matching compositor-fed SDL event instead.
      const bool intersects=backend==LinuxDisplayBackend::X11&&valid&&
        SDL_GetWindowPosition(window,&frame.x,&frame.y)&&
        SDL_GetWindowSize(window,&frame.w,&frame.h)&&windowIntersectsDisplay(frame,bounds);
      return linuxVisualOutputIdentity(backend,true,native,display,valid,intersects,observed);
    }
#elif defined(__ANDROID__)
    OutputIdentity androidWindowIdentity(SDL_Window* window) noexcept {
      const auto* driver=SDL_GetCurrentVideoDriver();
      if(!window||!driver||std::string_view(driver)!="android")return 0;
      if(SDL_GetWindowFlags(window)&(SDL_WINDOW_HIDDEN|SDL_WINDOW_MINIMIZED))return 0;
      return reinterpret_cast<OutputIdentity>(SDL_GetPointerProperty(SDL_GetWindowProperties(window),
        SDL_PROP_WINDOW_ANDROID_WINDOW_POINTER,nullptr));
    }
#endif
  }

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
#elif defined(__ANDROID__)
    output=androidWindowIdentity(window);
#elif defined(__linux__)
    output=linuxOutputIdentity(window,sampler.observedDisplay());
#else
    (void)window;
#endif
    sampler.refresh(context,WindowOutputSampler::Clock::now(),output,[&](OutputIdentity key) {
#if defined(_WIN32)
      auto result=readWindowsOutputCapabilities(key);
      return windowsOutputIdentity(window)==key?result:css::MediaOutputCapabilities{};
#elif defined(__APPLE__) && TARGET_OS_OSX
      return readMacOutputCapabilities(window,key);
#elif defined(__APPLE__) && TARGET_OS_IOS
      return readUIKitOutputCapabilities(window,key);
#elif defined(__ANDROID__)
      auto result=readAndroidOutputCapabilities(window,key);
      return androidWindowIdentity(window)==key?result:css::MediaOutputCapabilities{};
#elif defined(__linux__)
      css::MediaOutputCapabilities result;
      result.scan=x11::scan::current(window,static_cast<SDL_DisplayID>(key));
      return linuxOutputIdentity(window,sampler.observedDisplay())==key?withVisualOutput(result,true):css::MediaOutputCapabilities{};
#else
      (void)key;return css::MediaOutputCapabilities{};
#endif
    });
  }
}
