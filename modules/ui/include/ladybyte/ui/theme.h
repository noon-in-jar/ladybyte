#pragma once
#include <ladybyte/animation.h>
#include <ladybyte/graphics/canvas.h>
#include <ladybyte/ui/export.h>
#include <ladybyte/ui/layout.h>

#include <array>
#include <optional>

namespace ladybyte::ui {
  using graphics::Color;
  /// Base style selector.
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

  /// One transition configuration shared by the selected properties.
  struct Transition {
      std::string property = "all";
      animation::Seconds duration{}, delay{};
      animation::Easing timing = animation::Easing::ease();
  };

  enum class BorderStyle {
    None,
    Hidden,
    Solid,
    Dashed,
    Dotted
  };

  namespace detail {
    struct Line {
        std::optional<float> width;
        std::optional<BorderStyle> style;
        std::optional<Color> color;
        bool currentColor{};
    };

    struct Frame {
        // Clockwise from top for sides and top left for corners.
        std::array<Line, 4> sides{};
        std::array<std::optional<float>, 4> corners{};
        Line outline{};
        std::optional<float> offset;
    };
  }  // namespace detail

  /// Resolved colors, border geometry, padding and font.
  struct Style {
      Color background{0, 0, 0, 0}, foreground{32, 39, 52}, border{175, 182, 196};
      float borderWidth{}, radius{};
      Insets padding{};
      text::FontDescriptor font{};
      bool scrollable{};
      std::optional<float> width{}, height{};
      std::optional<Insets> margin{};
      std::optional<float> gap{};
      Color placeholder{116, 121, 130};
      graphics::ImageResource backgroundImage{};
      Transition transition{};
      detail::Frame frame{};
  };

  /// Base styles and interaction colors for one tree.
  struct LB_UI_API Theme {
      Style panel{{250, 251, 253}};
      Style toolbar{{230, 233, 239}, {32, 39, 52}, {175, 182, 196}, 0, 0, {8, 6, 8, 6}};
      Style label{};
      Style button{{255, 255, 255}, {32, 39, 52}, {175, 182, 196}, 1, 5, {12, 6, 12, 6}};
      Color hover{223, 234, 255}, pressed{178, 204, 249}, focus{46, 97, 192},
        disabled{137, 143, 154};
      /// Return a copy of the base style adjusted for state.
      Style resolve(Type, State) const;
  };
}  // namespace ladybyte::ui
