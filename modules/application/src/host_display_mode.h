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

#if defined(__APPLE__) && TARGET_OS_IOS
  std::optional<css::MediaDisplayMode> readUIKitWindowDisplayMode(SDL_Window*) noexcept;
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
#endif
    // Android's SDL native window property may outlive its surface;
    // a separate live Activity/window observation is still required.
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

  inline void refreshWindowDisplayMode(ui::Context& context,SDL_Window* window) {
    context.setHostDisplayMode(windowDisplayMode(window));
  }
}
