#include "host_media.h"
#include "host_forced_palette_sampler.h"
#include <string_view>
#include <memory>
#if defined(__linux__) && !defined(__ANDROID__)
#include "host_media_x11.h"
#endif

namespace ladybyte::application::detail {
  namespace {
    ReducedMotionSampler motion;
#if defined(__ANDROID__)
    ReducedDataSampler data;
#endif
    InputCapabilitySampler input;
    AccessibilityPreferenceSampler accessibility;
    ForcedPaletteSampler forced;
  }

  css::MediaInputCapabilities readSdlInputCapabilities() noexcept {
    const auto* driver = SDL_GetCurrentVideoDriver();
    if (!driver) return {};
    const std::string_view video{driver};
#if defined(_WIN32)
    return video == "windows" ? readNativeInputCapabilities() : css::MediaInputCapabilities{};
#elif defined(__ANDROID__)
    return video == "android" ? readNativeInputCapabilities() : css::MediaInputCapabilities{};
#elif defined(__APPLE__)
    return video == "uikit" || video == "cocoa" ?
      readNativeInputCapabilities() : css::MediaInputCapabilities{};
#elif defined(__linux__)
    const bool wayland = video == "wayland";
    const bool x11Driver = video == "x11";
    if (!wayland && !x11Driver) return {}; // dummy/offscreen or unverified drivers

    PointerFacts facts;
    if (wayland) {
      // SDL's Wayland backend registers/removes its logical pointer when
      // wl_seat advertises/removes that capability. Unlike X11's default
      // virtual master pointer, this is a real seat interaction mechanism.
      int count = 0;
      std::unique_ptr<SDL_MouseID, decltype(&SDL_free)> mice(SDL_GetMice(&count), SDL_free);
      if (mice) {
        facts.cursor = false;
        for (int i = 0; i < count; ++i)
          if (realMouseId(mice.get()[i])) { facts.cursor = true; break; }
      }
    }
    if (x11Driver && x11::cursorAvailable()) facts.cursor = true;
    int count = 0;
    std::unique_ptr<SDL_TouchID, decltype(&SDL_free)> touches(SDL_GetTouchDevices(&count), SDL_free);
    if (touches) {
      // Wayland registers direct touch from seat capabilities, even before
      // first contact. X11 may have no complete touch inventory.
      if (wayland) facts.directTouch = false;
      for (int i = 0; i < count; ++i) {
        const auto id = touches.get()[i];
        if (id == 0 || id == SDL_MOUSE_TOUCHID || id == SDL_PEN_TOUCHID) continue;
        const auto type = SDL_GetTouchDeviceType(id);
        if (directTouchId(id, type)) {
          facts.directTouch = true; break;
        }
        if (type == SDL_TOUCH_DEVICE_INVALID) facts.directTouch.reset();
      }
    }
    // Pen precision/hover and unproven X11 cursor mechanisms remain
    // unknown. A failed or empty optional XInput query is not absence.
    return inputCapabilities(facts, PrimaryInputPolicy::CursorFirst);
#else
    return {};
#endif
  }

  void refreshHostMedia(ui::Context& context) {
    const auto now = ReducedMotionSampler::Clock::now();
    motion.refresh(context, now, readNativeReducedMotion);
#if defined(__ANDROID__)
    data.refresh(context,now,[] {
      const auto* driver=SDL_GetCurrentVideoDriver();
      return driver&&std::string_view(driver)=="android"?readNativeReducedData():std::optional<bool>{};
    });
#elif defined(__APPLE__)
    const auto* driver=SDL_GetCurrentVideoDriver();
    const std::string_view video=driver?driver:"";
    context.setHostReducedData(video=="cocoa"||video=="uikit"?readNativeReducedData():std::optional<bool>{});
#else
    // Windows network cost/background-policy APIs and Linux metering
    // portals don't establish a foreground content preference. Leave
    // the default unknown and do not overwrite a verified host snapshot.
#endif
    input.refresh(context, now, readSdlInputCapabilities);
    accessibility.refresh(context, now, readNativeAccessibilityPreferences);
    forced.refresh(context,now,[] {
#if defined(_WIN32)
      const auto* driver=SDL_GetCurrentVideoDriver();
      if(driver&&std::string_view(driver)=="windows")return readWindowsForcedPalette();
#endif
      return HostForcedPalette{};
    });
  }

  void resetHostMedia() noexcept {
    motion.reset(); input.reset(); accessibility.reset(); forced.reset();
#if defined(__ANDROID__)
    data.reset();
#endif
    resetNativeHostMedia();
  }
}
