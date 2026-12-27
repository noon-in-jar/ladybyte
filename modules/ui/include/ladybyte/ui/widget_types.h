#pragma once
#include <string_view>
#include <cstddef>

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
    Figcaption,
    Window,
    Body,
    H1,
    H2,
    H3,
    H4,
    H5,
    H6,
    P,
    Pre,
    Blockquote,
    Br,
    Hr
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
      case Type::Window: return "html";
      case Type::Body: return "body";
      case Type::H1: return "h1";
      case Type::H2: return "h2";
      case Type::H3: return "h3";
      case Type::H4: return "h4";
      case Type::H5: return "h5";
      case Type::H6: return "h6";
      case Type::P: return "p";
      case Type::Pre: return "pre";
      case Type::Blockquote: return "blockquote";
      case Type::Br: return "br";
      case Type::Hr: return "hr";
      default: return {};
    }
  }

  constexpr bool isSemanticText(Type type) { return type >= Type::H1 && type <= Type::Blockquote; }
  constexpr bool isHeading(Type type) { return type >= Type::H1 && type <= Type::H6; }
  constexpr bool isTextBlock(Type type) { return isSemanticText(type) || type == Type::Br; }
  constexpr bool isRuleType(Type type) { return type == Type::Separator || type == Type::Hr; }
  constexpr bool isSemanticContainer(Type type) { return type >= Type::Div && type <= Type::Body; }

  // Document root ownership is shared by the adapters.
  constexpr bool allowsChild(Type parent, Type child, std::size_t index) {
    if (child == Type::Window) return false;
    if (parent == Type::Window) return child == Type::Body && index == 0;
    return child != Type::Body;
  }
  constexpr float headingScale(Type type) {
    switch (type) {
      case Type::H1: return 2.f;
      case Type::H2: return 1.5f;
      case Type::H3: return 1.17f;
      case Type::H5: return .83f;
      case Type::H6: return .67f;
      default: return 1.f;
    }
  }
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
