#pragma once
#include <ladybyte/core/events/event.h>

#include <string>
#include <utility>
#include <vector>

namespace ladybyte::ui {
  /// User-initiated disclosure transition. Programmatic assignments are silent.
  struct DisclosureChanged final : core::Event {
    explicit DisclosureChanged(bool open) : open(open) {}
    bool open;
  };

  /// Synchronous button activation.
  struct Clicked final : core::Event {};

  /// Application-owned form data in tree order, including repeated names.
  struct FormSubmitted final : core::Event {
      explicit FormSubmitted(std::vector<std::pair<std::string,std::string>> fields) : fields(std::move(fields)) {}
      std::vector<std::pair<std::string,std::string>> fields;
  };
  struct FormInvalid final : core::Event {
      explicit FormInvalid(std::string field) : field(std::move(field)) {}
      std::string field;
  };
  /// Request application-owned state restoration.
  struct FormReset final : core::Event {};

  /// Explicit inline link activation. The host decides whether/how to navigate.
  struct LinkActivated final : core::Event {
      LinkActivated(std::string href, std::size_t index) : href(std::move(href)), index(index) {}
      std::string href;
      std::size_t index; // Zero-based anchor index in document order.
  };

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
