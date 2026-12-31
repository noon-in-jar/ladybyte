#include "host_media.h"
#include <string_view>
#include <memory>

namespace ladybyte::application::detail {
  namespace {
    ReducedMotionSampler motion;
    InputCapabilitySampler input;
  }

  css::MediaInputCapabilities readSdlInputCapabilities() noexcept {
    const auto* driver = SDL_GetCurrentVideoDriver();
    if (!driver) return {};
    const std::string_view video{driver};
#if defined(_WIN32)
    return video == "windows" ? readNativeInputCapabilities() : css::MediaInputCapabilities{};
#elif defined(__ANDROID__)
    return video == "android" ? readNativeInputCapabilities() : css::MediaInputCapabilities{};
#elif defined(__linux__)
    const bool wayland = video == "wayland";
    const bool x11 = video == "x11";
    if (!wayland && !x11) return {}; // dummy/offscreen or unverified drivers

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
    // Pen precision/hover and an X11 virtual cursor's hardware backing are
    // not established by these SDL lists. Keep those facts unknown.
    return inputCapabilities(facts, PrimaryInputPolicy::CursorFirst);
#else
    return {};
#endif
  }

  void refreshHostMedia(ui::Context& context) {
    const auto now = ReducedMotionSampler::Clock::now();
    motion.refresh(context, now, readNativeReducedMotion);
    input.refresh(context, now, readSdlInputCapabilities);
  }

  void resetHostMedia() noexcept { motion.reset(); input.reset(); resetNativeHostMedia(); }
}
