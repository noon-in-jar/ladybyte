#pragma once

#include <ladybyte/ui/context.h>
#include <chrono>
#include <optional>
#include <utility>
#include <SDL3/SDL.h>

namespace ladybyte::application::detail {
  // The actual OS preference, not the current theme or animation state.
  // Unsupported or unreadable hosts return an absent value.
  std::optional<bool> readNativeReducedMotion() noexcept;
  void resetNativeHostMedia() noexcept;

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

  class InputCapabilitySampler : public HostMediaSampler<css::MediaInputCapabilities> {
    public:
      template<class Reader>
      void refresh(ui::Context& context, Clock::time_point now, Reader&& reader) {
        // Deliver cached facts to all windows, including newly shown ones.
        context.setHostInputCapabilities(sample(now, std::forward<Reader>(reader)));
      }
  };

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

  css::MediaInputCapabilities readSdlInputCapabilities() noexcept;
  void refreshHostMedia(ui::Context&);
  void resetHostMedia() noexcept;
}
