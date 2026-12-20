#pragma once
#include <ladybyte/core/events/event_dispatcher.h>
#include <ladybyte/ui/layout.h>

namespace ladybyte::ui {
  /// Pointer, focus, cancellation and keyboard notifications.
  enum class Action {
    Move,
    Down,
    Up,
    Leave,
    Enter,
    Focus,
    Blur,
    Cancel,
    KeyDown,
    KeyUp,
    Wheel
  };

  struct Modifiers {
      bool ctrl{}, shift{}, alt{}, meta{};
      bool operator==(const Modifiers&) const = default;
  };

  /// Logical pointer position or layout key and repeat flag.
  struct Input : core::Event {
      explicit Input(Action action,
        Vec2 position = {},
        std::uint32_t key = 0,
        bool repeat = false,
        Modifiers modifiers = {},
        Vec2 delta = {})
        : action(action),
          position(position),
          key(key),
          repeat(repeat),
          modifiers(modifiers),
          delta(delta) {
      }

      Action action;
      Vec2 position;
      std::uint32_t key;
      bool repeat;
      Modifiers modifiers;
      Vec2 delta;
  };

  /// Synchronous button activation.
  struct Clicked final : core::Event {};
}  // namespace ladybyte::ui
