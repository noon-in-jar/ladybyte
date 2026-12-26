#pragma once
#include <ladybyte/core/events/event.h>

#include <string>
#include <utility>

namespace ladybyte::ui {
  /// Synchronous button activation.
  struct Clicked final : core::Event {};

  /// User activation changed a toggle. Programmatic setters are silent.
  struct CheckedChanged final : core::Event {
      explicit CheckedChanged(bool checked) : checked(checked) {}
      bool checked;
  };

  /// Index chosen by the user.
  struct SelectionChanged final : core::Event {
      explicit SelectionChanged(int index) : index(index) {}
      int index;
  };

  /// New numeric value after user input.
  struct ValueChanged final : core::Event {
      explicit ValueChanged(double value)
        : value(value) {
      }

      double value;
  };

  /// A committed user edit. Programmatic assignments are silent.
  struct TextChanged final : core::Event {
      explicit TextChanged(std::string text)
        : value(std::move(text)) {
      }

      std::string value;
  };

  /// Enter requested submission instead of a line break.
  struct Submitted final : core::Event {
      explicit Submitted(std::string text)
        : value(std::move(text)) {
      }

      std::string value;
  };
}  // namespace ladybyte::ui
