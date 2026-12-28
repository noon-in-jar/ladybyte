#include <ladybyte/ui/context.h>

#include <algorithm>
#include <cmath>
#include <limits>

namespace ladybyte::ui {
  namespace {
    using Clock = Context::AnimationClock;
    using animation::Seconds;
    using namespace std::chrono_literals;

    float mix(float a, float b, double t) {
      return static_cast<float>(
        std::clamp(animation::interpolate(a, b, t), 0., double(std::numeric_limits<float>::max())));
    }

    Insets mix(Insets a, Insets b, double t) {
      return {mix(a.left, b.left, t),
        mix(a.top, b.top, t),
        mix(a.right, b.right, t),
        mix(a.bottom, b.bottom, t)};
    }

    Color mix(Color a, Color b, double t) {
      auto channel = [t](double from, double to) {
        return static_cast<std::uint8_t>(
          std::round(std::clamp(animation::interpolate(from, to, t), 0., 255.)));
      };
      return {channel(a.red, b.red),
        channel(a.green, b.green),
        channel(a.blue, b.blue),
        channel(a.alpha, b.alpha)};
    }

    // Each property keeps its own start so unrelated style updates cannot restart it.
    template <class T>
    struct Track {
        std::optional<T> target;
        T from{};
        Clock::time_point start{};
        Seconds duration{}, delay{};
        animation::Easing timing;

        Seconds elapsed(Clock::time_point now) const {
          return Seconds(now - start) - delay;
        }

        bool finished(Clock::time_point now) const {
          return duration.count() == 0 || elapsed(now) >= duration
            || Seconds(now - start) >= duration + delay;
        }

        T sample(Clock::time_point now) const {
          if (finished(now)) {
            return *target;
          }
          if (elapsed(now).count() < 0) {
            return from;
          }
          return mix(from, *target, timing(animation::progress(elapsed(now), duration)));
        }
    };
  }  // namespace

  struct detail::Transitions {
      Track<Color> background, foreground, border, placeholder;
      Track<float> radius, borderWidth, fontSize, width, height, gap;
      Track<Insets> padding, margin;
      Clock::time_point next = Clock::time_point::max();
      bool layout{}, registered{};
  };

  void Element::animate(Style& s) const {
    auto& config = s.transition;
    if (!std::isfinite(config.duration.count()) || !std::isfinite(config.delay.count())
      || config.duration.count() <= 0 || config.property == "none") {
      transitions_.reset();
      return;
    }
    if (!transitions_) {
      transitions_ = std::make_shared<detail::Transitions>();
    }
    auto& state = *transitions_;
    auto now = context_->frameTime_;
    state.next = Clock::time_point::max();
    state.layout = false;
    auto apply =
      [&]<class T>(Track<T>& track, T& value, std::string_view property, bool layout = false) {
        if (!track.target || (config.property != "all" && config.property != property)) {
          track.target = value;
          track.duration = {};
          return;
        }
        if (value != *track.target) {
          track.from = track.sample(now);
          track.target = value;
          track.start = now;
          track.delay = config.delay;
          track.duration = track.from == value ? Seconds{} : config.duration;
          track.timing = config.timing;
        }
        auto elapsed = track.elapsed(now);
        if (track.finished(now)) {
          return;
        }
        value = track.sample(now);
        // Sleep through positive delays. Bound conversion even for extremely large CSS times.
        Seconds wait = elapsed.count() < 0 ? std::min(-elapsed, Seconds(24h))
                                           : std::min(Seconds(16ms), track.duration - elapsed);
        auto interval = std::chrono::ceil<Clock::duration>(wait);
        if (now <= Clock::time_point::max() - interval) {
          state.next = std::min(state.next, now + interval);
        }
        state.layout |= layout;
      };
    auto optional = [&](auto& track, auto& value, std::string_view property) {
      if (value) {
        apply(track, *value, property, true);
      } else {
        track.target.reset();
      }
    };
    apply(state.background, s.background, "background-color");
    apply(state.foreground, s.foreground, "color");
    apply(state.border, s.border, "border-color");
    apply(state.placeholder, s.placeholder, "placeholder-color");
    apply(state.radius, s.radius, "border-radius");
    apply(state.borderWidth, s.borderWidth, "border-width", true);
    apply(state.fontSize, s.font.size, "font-size", true);
    s.font.size = std::max(s.font.size, std::numeric_limits<float>::min());
    apply(state.padding, s.padding, "padding", true);
    optional(state.margin, s.margin, "margin");
    optional(state.width, s.width, "width");
    optional(state.height, s.height, "height");
    optional(state.gap, s.gap, "gap");
    if (!state.registered && state.next != Clock::time_point::max()) {
      context_->animations_.push_back(transitions_);
      state.registered = true;
    }
  }

  Context::AnimationClock::time_point Context::animationDeadline() const {
    auto next = progressFrame_;
    for (auto& weak : animations_) {
      if (auto active = weak.lock()) {
        next = std::min(next, active->next);
      }
    }
    return next;
  }

  void Context::advanceAnimations(AnimationClock::time_point now) {
    frameTime_ = std::max(frameTime_, now);
    if(progressFrame_!=AnimationClock::time_point::max()&&progressFrame_<=frameTime_) {
      progressFrame_=AnimationClock::time_point::max();
      invalidatePaint();
    }
    // Consumed requests are renewed only by styles still presented in the next frame.
    std::erase_if(animations_, [&](auto& weak) {
      auto active = weak.lock();
      if (!active) {
        return true;
      }
      if (active->next > frameTime_ && active->next != AnimationClock::time_point::max()) {
        return false;
      }
      if (active->next <= frameTime_) {
        layoutDirty_ |= active->layout;
        invalidatePaint();
      }
      active->registered = false;
      return true;
    });
  }
}  // namespace ladybyte::ui
