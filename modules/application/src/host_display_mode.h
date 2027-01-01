#pragma once

#include <ladybyte/ui/context.h>
#include <SDL3/SDL_video.h>
#include <string_view>
#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

namespace ladybyte::application::detail {
  // SDL desktop fullscreen is an applied window state. Mobile SDL
  // fullscreen can be a successful system-UI style request even in a
  // multiwindow environment, rather than actual full-display presentation.
  enum class DisplayModeHost { Unknown, Desktop, Mobile };
  inline DisplayModeHost displayModeHost(std::string_view driver) noexcept {
    if(driver=="windows"||driver=="cocoa"||driver=="x11"||driver=="wayland")
      return DisplayModeHost::Desktop;
    if(driver=="android"||driver=="uikit")return DisplayModeHost::Mobile;
    return DisplayModeHost::Unknown;
  }

  inline std::optional<css::MediaDisplayMode> classifyDisplayMode(
      DisplayModeHost host,bool nativeSurface,SDL_WindowFlags flags) noexcept {
    using D=css::MediaDisplayMode;
    if(host!=DisplayModeHost::Desktop||!nativeSurface||
        (flags&(SDL_WINDOW_HIDDEN|SDL_WINDOW_MINIMIZED|SDL_WINDOW_EXTERNAL|
                SDL_WINDOW_TOOLTIP|SDL_WINDOW_POPUP_MENU)))return {};
    // A real desktop application window has no browser navigation
    // chrome. A borderless or maximized window is not fullscreen.
    return flags&SDL_WINDOW_FULLSCREEN?D::Fullscreen:D::Standalone;
  }

  inline std::optional<css::MediaDisplayMode> classifyAndroidPresentation(
      bool nativeSurface,SDL_WindowFlags flags,std::uint64_t before,std::uint64_t after) noexcept {
    using D=css::MediaDisplayMode;
    if(!nativeSurface||before!=after||(flags&(SDL_WINDOW_HIDDEN|SDL_WINDOW_MINIMIZED|
        SDL_WINDOW_EXTERNAL|SDL_WINDOW_TOOLTIP|SDL_WINDOW_POPUP_MENU)))return {};
    // The low two bits are an observed mode; upper bits identify the
    // UI-thread lifecycle publication, including surface replacement.
    const auto code=after&3u;
    if(code==2)return D::PictureInPicture; // actual Activity PiP state
    if(code!=1||(flags&(SDL_WINDOW_FULLSCREEN|SDL_WINDOW_BORDERLESS)))return {};
    return D::Standalone;
  }
  inline std::optional<bool> classifyAndroidInversion(
      bool nativeSurface,SDL_WindowFlags flags,std::uint64_t before,std::uint64_t after) noexcept {
    if(!nativeSurface||before!=after||(flags&(SDL_WINDOW_HIDDEN|SDL_WINDOW_MINIMIZED|
        SDL_WINDOW_EXTERNAL|SDL_WINDOW_TOOLTIP|SDL_WINDOW_POPUP_MENU)))return {};
    switch(after&3u) {
      case 1:return false;
      case 2:return true;
      default:return {};
    }
  }
#if defined(__APPLE__) && TARGET_OS_IOS
  std::optional<bool> readUIKitWindowInversion(SDL_Window*) noexcept;
  std::optional<css::MediaDisplayMode> readUIKitWindowDisplayMode(SDL_Window*) noexcept;
#elif defined(__ANDROID__)
  std::optional<css::MediaDisplayMode> readAndroidWindowDisplayMode(SDL_Window*) noexcept;
  std::optional<bool> readAndroidWindowInversion(SDL_Window*) noexcept;
#endif
  inline std::optional<css::MediaDisplayMode> windowDisplayMode(SDL_Window* window) noexcept {
    const auto* name=SDL_GetCurrentVideoDriver();
    if(!window||!name)return {};
    const std::string_view driver(name);
    const auto host=displayModeHost(driver);
    if(host==DisplayModeHost::Unknown)return {};
    const auto id=SDL_GetWindowID(window);
    if(!id||SDL_GetWindowFromID(id)!=window)return {};
#if defined(__APPLE__) && TARGET_OS_IOS
    if(driver=="uikit")return readUIKitWindowDisplayMode(window);
#elif defined(__ANDROID__)
    if(driver=="android")return readAndroidWindowDisplayMode(window);
#endif
    // Unhandled mobile drivers have no native presentation observation.
    if(host!=DisplayModeHost::Desktop)return {};
    const auto properties=SDL_GetWindowProperties(window);
    if(!properties)return {};
    const auto pointer=[&](const char* key){
      return SDL_GetPointerProperty(properties,key,nullptr)!=nullptr;
    };
    bool native=false;
    if(driver=="windows")native=pointer(SDL_PROP_WINDOW_WIN32_HWND_POINTER);
    else if(driver=="cocoa")native=pointer(SDL_PROP_WINDOW_COCOA_WINDOW_POINTER);
    else if(driver=="x11")native=pointer(SDL_PROP_WINDOW_X11_DISPLAY_POINTER)&&
      SDL_GetNumberProperty(properties,SDL_PROP_WINDOW_X11_WINDOW_NUMBER,0)>0;
    else if(driver=="wayland")native=pointer(SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER)&&
      pointer(SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER)&&pointer(SDL_PROP_WINDOW_WAYLAND_XDG_TOPLEVEL_POINTER);
    // SDL_GetWindowFlags includes cached pending flags on hidden windows;
    // classifyDisplayMode excludes hidden/minimized windows before testing
    // fullscreen. SDL emits enter/leave events on applied desktop changes.
    return classifyDisplayMode(host,native,SDL_GetWindowFlags(window));
  }

  inline std::optional<bool> windowInvertedColors(SDL_Window* window) noexcept {
    const auto* name=SDL_GetCurrentVideoDriver();
    if(!window||!name)return {};
    const auto id=SDL_GetWindowID(window);
    if(!id||SDL_GetWindowFromID(id)!=window)return {};
    const auto flags=SDL_GetWindowFlags(window);
    if(flags&(SDL_WINDOW_HIDDEN|SDL_WINDOW_MINIMIZED|SDL_WINDOW_EXTERNAL|
             SDL_WINDOW_TOOLTIP|SDL_WINDOW_POPUP_MENU))return {};
#if defined(__APPLE__) && TARGET_OS_IOS
    if(std::string_view(name)=="uikit")return readUIKitWindowInversion(window);
#elif defined(__ANDROID__)
    if(std::string_view(name)=="android")return readAndroidWindowInversion(window);
#endif
    // No reliable full-output evidence on desktop or software hosts.
    return {};
  }

  inline void refreshWindowDisplayMode(ui::Context& context,SDL_Window* window) {
    context.setHostDisplayMode(windowDisplayMode(window));
    context.setHostInvertedColors(windowInvertedColors(window));
  }
}
