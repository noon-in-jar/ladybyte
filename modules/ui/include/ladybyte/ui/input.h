#pragma once
#include <ladybyte/core/events/event_dispatcher.h>
#include <ladybyte/ui/layout.h>
#include <ladybyte/ui/widget_events.h>

namespace ladybyte::ui {
  /// Sequential and physical focus traversal in logical screen coordinates.
  enum class FocusDirection {
    Left,
    Right,
    Up,
    Down,
    Next,
    Previous,
    First,
    Last
  };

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
    Wheel,
    Text,
    Composition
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
      /// Committed or preedit UTF-8 for Text and Composition actions.
      std::string text;
      /// True for a touch-generated primary pointer (no persistent hover).
      bool touchPointer{};
  };

  /// Typed projection of a routed input notification.
  template <Action Kind>
  struct PointerEvent final : Input {
      explicit PointerEvent(const Input& input)
        : Input(input) {
      }
  };

  using PointerDown = PointerEvent<Action::Down>;
  using PointerMove = PointerEvent<Action::Move>;
  using PointerUp = PointerEvent<Action::Up>;
}  // namespace ladybyte::ui
