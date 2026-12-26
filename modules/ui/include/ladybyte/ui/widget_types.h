#pragma once

namespace ladybyte::ui {
  /// Semantic widget type shared by the UI backends.
  enum class Type {
    Panel,
    Toolbar,
    Label,
    Button,
    Element,
    MenuBar,
    CheckBox,
    RadioButton,
    Switch,
    Slider,
    SpinBox,
    ComboBox,
    ProgressBar,
    Separator,
    Canvas,
    Image,
    TextInput,
    TextArea,
    ScrollBar,
    Select,
    ColorPicker,
    DatePicker
  };

  /// Transient visual state for theme lookup.
  struct State {
      bool hovered{}, pressed{}, focused{}, disabled{}, checked{};
      /// Computed indicator and inclusive subtree states.
      bool focusVisible{}, focusWithin{};
  };

  /// Inclusive finite numeric bounds and keyboard increment.
  struct Range {
      double minimum = 0, maximum = 100, step = 1;
      bool operator==(const Range&) const = default;
  };
}  // namespace ladybyte::ui
