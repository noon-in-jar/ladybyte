#pragma once

#include <ladybyte/ui/context.h>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <optional>
#include <utility>
#include <SDL3/SDL.h>

namespace ladybyte::application::detail {
  // The actual OS preference, not the current theme or animation state.
  // Unsupported or unreadable hosts return an absent value.
  std::optional<bool> readNativeReducedMotion() noexcept;
  void resetNativeHostMedia() noexcept;
#if defined(__ANDROID__) || defined(__APPLE__)
  std::optional<bool> readNativeReducedData() noexcept;
#endif

  // Android's per-caller background status can also be ENABLED solely
  // because this UID is restricted. That value does not prove Data Saver.
  inline std::optional<bool> androidReducedDataPreference(std::uint64_t before,
                                                           std::uint64_t after) noexcept {
    if(before!=after)return {};
    switch(after&3u) {
      case 1:return false; // RESTRICT_BACKGROUND_STATUS_DISABLED
      case 2:return true;  // RESTRICT_BACKGROUND_STATUS_WHITELISTED
      default:return {};  // absent, or ambiguous ENABLED
    }
  }
  css::MediaAccessibilityPreferences readNativeAccessibilityPreferences() noexcept;

  // One main-thread sample is shared by all SDL windows, including windows
  // created outside Application. The event loop already wakes periodically;
  // no new timer, event filter or per-window OS lookup is needed.
  template<class Value>
  class HostMediaSampler {
    public:
      using Clock = std::chrono::steady_clock;
      static constexpr auto interval = std::chrono::seconds{1};

      template<class Reader>
      Value sample(Clock::time_point now, Reader&& reader) {
        if (!sampledAt_ || now - *sampledAt_ >= interval) {
          latest_ = std::forward<Reader>(reader)();
          sampledAt_ = now;
        }
        return latest_;
      }

      void reset() noexcept { sampledAt_.reset(); latest_ = {}; }

    private:
      std::optional<Clock::time_point> sampledAt_;
      Value latest_{};
  };

  class ReducedMotionSampler : public HostMediaSampler<std::optional<bool>> {
    public:
      template<class Reader>
      void refresh(ui::Context& context, Clock::time_point now, Reader&& reader) {
        context.setHostReducedMotion(sample(now, std::forward<Reader>(reader)));
      }
  };

  class ReducedDataSampler : public HostMediaSampler<std::optional<bool>> {
    public:
      template<class Reader>
      void refresh(ui::Context& context, Clock::time_point now, Reader&& reader) {
        context.setHostReducedData(sample(now, std::forward<Reader>(reader)));
      }
  };

  class InputCapabilitySampler : public HostMediaSampler<css::MediaInputCapabilities> {
    public:
      template<class Reader>
      void refresh(ui::Context& context, Clock::time_point now, Reader&& reader) {
        // Deliver cached facts to all windows, including newly shown ones.
        context.setHostInputCapabilities(sample(now, std::forward<Reader>(reader)));
      }
  };

  class AccessibilityPreferenceSampler : public HostMediaSampler<css::MediaAccessibilityPreferences> {
    public:
      template<class Reader>
      void refresh(ui::Context& context, Clock::time_point now, Reader&& reader) {
        context.setHostAccessibilityPreferences(sample(now, std::forward<Reader>(reader)));
      }
  };

  // Host contrast preferences do not imply that a forced palette is active.
  inline std::optional<css::MediaContrast> increasedContrast(std::optional<bool> increased) {
    if (!increased) return {};
    return *increased ? css::MediaContrast::More : css::MediaContrast::NoPreference;
  }
  inline std::optional<css::MediaContrast> androidContrast(float value) {
    if (!std::isfinite(value) || value < -1.f || value > 1.f) return {};
    if (value > 0.f) return css::MediaContrast::More;
    if (value < 0.f) return css::MediaContrast::Less;
    return css::MediaContrast::NoPreference;
  }
  inline css::MediaAccessibilityPreferences windowsAccessibilityPreferences(
      std::optional<bool> highContrast, std::optional<bool> advancedEffects) {
    css::MediaAccessibilityPreferences out;
    out.contrast = increasedContrast(highContrast);
    if (advancedEffects) out.reducedTransparency = !*advancedEffects;
    return out;
  }

  enum class PrimaryInputPolicy { CursorFirst, TouchFirst };
  struct PointerFacts {
    // False means the corresponding mechanism was reliably ruled out.
    std::optional<bool> cursor, directTouch;
    // Other devices (e.g. pens) might not be enumerable by the host.
    std::optional<bool> additionalCoarse, additionalFine, additionalHover;
  };

  inline std::optional<bool> anyFact(std::optional<bool> a, std::optional<bool> b) {
    if (a == true || b == true) return true;
    if (a == false && b == false) return false;
    return {};
  }

  inline css::MediaInputCapabilities inputCapabilities(
      const PointerFacts& facts, PrimaryInputPolicy policy) {
    using P = css::MediaPointer;
    css::MediaInputCapabilities out;
    out.anyCoarse = anyFact(facts.directTouch, facts.additionalCoarse);
    out.anyFine = anyFact(facts.cursor, facts.additionalFine);
    out.anyHover = anyFact(facts.cursor, facts.additionalHover);
    // Primary is a stable host policy, not the most recent pointer event.
    if (policy == PrimaryInputPolicy::CursorFirst) {
      if (facts.cursor == true) { out.primaryPointer = P::Fine; out.primaryHover = true; }
      else if (facts.cursor == false && facts.directTouch == true) {
        out.primaryPointer = P::Coarse; out.primaryHover = false;
      }
    } else {
      if (facts.directTouch == true) { out.primaryPointer = P::Coarse; out.primaryHover = false; }
      else if (facts.directTouch == false && facts.cursor == true) {
        out.primaryPointer = P::Fine; out.primaryHover = true;
      }
    }
    if (out.anyCoarse == false && out.anyFine == false && out.anyHover == false) {
      out.primaryPointer = P::None; out.primaryHover = false;
    }
    return out;
  }

  inline bool realMouseId(SDL_MouseID id) {
    return id != 0 && id != SDL_TOUCH_MOUSEID && id != SDL_PEN_MOUSEID;
  }
  inline bool directTouchId(SDL_TouchID id, SDL_TouchDeviceType type) {
    return id != 0 && id != SDL_MOUSE_TOUCHID && id != SDL_PEN_TOUCHID &&
      type == SDL_TOUCH_DEVICE_DIRECT;
  }

  // Android InputDevice.getSources() contains both type and class bits.
  // Never test only the shared low-order pointer class bit.
  struct AndroidDeviceFacts {
    static constexpr std::uint32_t touchscreen=0x00001002, mouse=0x00002002,
      stylus=0x00004002, bluetoothStylus=0x0000c002, touchpad=0x00100008,
      mouseRelative=0x00020004;
    static constexpr std::uint32_t pointerClass=0x00000002, positionClass=0x00000008;
    // Public keyboard, D-pad, gamepad, joystick, trackball navigation,
    // touch navigation, rotary, HDMI and sensor source types.
    static constexpr std::uint32_t knownNonPointer=0x00000101|0x00000201|0x00000401|
      0x01000010|0x00010004|0x00200000|0x00400000|0x02000001|0x04000000;
    static constexpr std::uint32_t knownSources=knownNonPointer|touchscreen|mouse|
      stylus|bluetoothStylus|touchpad|mouseRelative;
    bool cursor{}, touch{}, ambiguous{}, partial{};

    void observe(std::uint32_t sources, bool virtualDevice, bool enabled) {
      if (virtualDevice || !enabled) return;
      const auto has=[&](std::uint32_t mask){return (sources & mask)==mask;};
      const bool pen=has(stylus)||has(bluetoothStylus);
      const bool cursorSource=has(mouse);
      touch |= has(touchscreen);
      // A drawing tablet can expose both SOURCE_MOUSE and SOURCE_STYLUS.
      // Its source bits alone cannot prove convenient hover or fine accuracy.
      cursor |= cursorSource && !pen;
      ambiguous |= sources==0 || (sources & ~knownSources)!=0 ||
        pen || (has(touchpad)&&!cursorSource) ||
        (has(mouseRelative)&&!cursorSource) ||
        ((sources & pointerClass)!=0 && !has(touchscreen) && !cursorSource && !pen) ||
        ((sources & positionClass)!=0 && !has(touchpad));
    }

    css::MediaInputCapabilities capabilities() const {
      PointerFacts facts;
      if (cursor) facts.cursor=true;
      else if (!partial && !ambiguous) facts.cursor=false;
      if (touch) facts.directTouch=true;
      else if (!partial) facts.directTouch=false;
      if (!partial && !ambiguous)
        facts.additionalCoarse=facts.additionalFine=facts.additionalHover=false;
      return inputCapabilities(facts,PrimaryInputPolicy::TouchFirst);
    }
  };

  struct WindowsDeviceFacts {
    // Successful inventories can rule out touch or a pen digitizer.
    std::optional<bool> rawMouse, touch, pen;
    bool precisionTouchpad{}, mouseMetricAbsent{}, remoteSession{};

    css::MediaInputCapabilities capabilities() const {
      PointerFacts facts;
      if (rawMouse==true || precisionTouchpad) facts.cursor=true;
      // The Win32 mouse metric can be positive for a port or virtual device.
      // Raw Input may omit remote-session input, so it cannot prove absence alone.
      else if (rawMouse==false && mouseMetricAbsent && !remoteSession) facts.cursor=false;
      facts.directTouch=remoteSession && touch==false?std::nullopt:touch;
      if (pen==false && !remoteSession)
        facts.additionalCoarse=facts.additionalFine=facts.additionalHover=false;
      // Choose touch when a directly observed touchscreen is available and
      // the complete local Raw Input list lacks a mouse (e.g. a tablet).
      // This is a primary-device policy, not proof the union lacks a cursor.
      const bool touchFirst=touch==true && rawMouse==false && !precisionTouchpad && !remoteSession;
      return inputCapabilities(facts,touchFirst?PrimaryInputPolicy::TouchFirst:PrimaryInputPolicy::CursorFirst);
    }
  };

#if defined(_WIN32) || defined(__ANDROID__) || defined(__APPLE__)
  css::MediaInputCapabilities readNativeInputCapabilities() noexcept;
#endif
  css::MediaInputCapabilities readSdlInputCapabilities() noexcept;
  void refreshHostMedia(ui::Context&);
  void resetHostMedia() noexcept;
}
