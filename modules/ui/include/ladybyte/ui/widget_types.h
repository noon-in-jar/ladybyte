#pragma once
#include <string_view>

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
    DatePicker,
    Div,
    Span,
    Address,
    Article,
    Aside,
    Footer,
    Header,
    Hgroup,
    Main,
    Nav,
    Section,
    Search,
    Figure,
    Figcaption
  };

  /// Semantic containers retain distinct identity while reusing panel layout.
  constexpr std::string_view semanticTag(Type type) {
    switch (type) {
      case Type::Div: return "div";
      case Type::Span: return "span";
      case Type::Address: return "address";
      case Type::Article: return "article";
      case Type::Aside: return "aside";
      case Type::Footer: return "footer";
      case Type::Header: return "header";
      case Type::Hgroup: return "hgroup";
      case Type::Main: return "main";
      case Type::Nav: return "nav";
      case Type::Section: return "section";
      case Type::Search: return "search";
      case Type::Figure: return "figure";
      case Type::Figcaption: return "figcaption";
      default: return {};
    }
  }

  constexpr bool isSemanticContainer(Type type) { return !semanticTag(type).empty(); }
  constexpr bool isPanelType(Type type) {
    return type == Type::Panel || type == Type::Toolbar || isSemanticContainer(type);
  }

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
