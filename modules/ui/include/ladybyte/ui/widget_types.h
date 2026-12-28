#pragma once
#include <string_view>
#include <string>
#include <utility>
#include <vector>
#include <cstddef>

namespace ladybyte::ui {
  /// Author-defined, non-behavioral data-* attributes for styling.
  using DataAttributes = std::vector<std::pair<std::string,std::string>>;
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
    Hr,
    Ul, Ol, Li, ListMenu, Dl, Dt, Dd,
    Form, Fieldset, Legend, Output, Meter,
    Table, Caption, Colgroup, Col, Thead, Tbody, Tfoot, Tr, Th, Td,
    Details, Summary,
    Portal, Popup, Dialog, FileInput, Picture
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
      case Type::Ul: return "ul";
      case Type::Ol: return "ol";
      case Type::Li: return "li";
      case Type::ListMenu: return "menu";
      case Type::Dl: return "dl";
      case Type::Dt: return "dt";
      case Type::Dd: return "dd";
      case Type::Form: return "form";
      case Type::Fieldset: return "fieldset";
      case Type::Legend: return "legend";
      case Type::Output: return "output";
      case Type::Meter: return "meter";
      case Type::Table: return "table";
      case Type::Caption: return "caption";
      case Type::Colgroup: return "colgroup";
      case Type::Col: return "col";
      case Type::Thead: return "thead";
      case Type::Tbody: return "tbody";
      case Type::Tfoot: return "tfoot";
      case Type::Tr: return "tr";
      case Type::Th: return "th";
      case Type::Td: return "td";
      case Type::Details: return "details";
      case Type::Summary: return "summary";
      case Type::Portal: return "portal";
      case Type::Popup: return "popover";
      case Type::Dialog: return "dialog";
      default: return {};
    }
  }

  constexpr bool isSemanticText(Type type) { return (type >= Type::H1 && type <= Type::Blockquote) || type == Type::Legend || type == Type::Output; }
  constexpr bool isHeading(Type type) { return type >= Type::H1 && type <= Type::H6; }
  constexpr bool isTextBlock(Type type) { return isSemanticText(type) || type == Type::Br; }
  constexpr bool isRuleType(Type type) { return type == Type::Separator || type == Type::Hr; }
  constexpr bool isList(Type type) { return type == Type::Ul || type == Type::Ol || type == Type::ListMenu; }
  constexpr bool isListMember(Type type) { return type == Type::Li || type == Type::Dt || type == Type::Dd; }
  constexpr bool isTablePart(Type type) { return type >= Type::Table && type <= Type::Td; }
  constexpr bool isTableSection(Type type) { return type == Type::Thead || type == Type::Tbody || type == Type::Tfoot; }
  constexpr bool isTableCell(Type type) { return type == Type::Th || type == Type::Td; }
  constexpr bool isTableMetadata(Type type) { return type == Type::Colgroup || type == Type::Col; }
  constexpr bool isTableStructure(Type type) { return isTablePart(type) && type != Type::Table && type != Type::Caption && !isTableCell(type); }
  constexpr bool isSemanticContainer(Type type) {
    return (type >= Type::Div && type <= Type::Body) || isList(type) || isListMember(type) || type == Type::Dl || type == Type::Form || type == Type::Fieldset || isTablePart(type) || type == Type::Details;
  }
  constexpr bool requiresDocumentParent(Type type) { return type == Type::Body || isListMember(type) || type == Type::Legend || (isTablePart(type) && type != Type::Table) || type == Type::Summary; }
  /// CSS list-style-type values supported by all renderers.
  enum class ListStyle { None, Disc, Circle, Square, Decimal, DecimalLeadingZero, LowerAlpha, UpperAlpha, LowerRoman, UpperRoman };

  // Document root ownership is shared by the adapters.
  constexpr bool allowsChild(Type parent, Type child, std::size_t index) {
    if (child == Type::Window) return false;
    if (parent == Type::Window) return child == Type::Body && index == 0;
    if (isList(parent)) return child == Type::Li;
    if (parent == Type::Dl) return child == Type::Dt || child == Type::Dd;
    if (child == Type::Legend) return parent == Type::Fieldset && index == 0;
    if (child == Type::Summary) return parent == Type::Details && index == 0;
    if (parent == Type::Form && child == Type::Form) return false;
    if (parent == Type::Table)
      return child == Type::Caption || child == Type::Colgroup || isTableSection(child) || child == Type::Tr;
    if (parent == Type::Colgroup) return child == Type::Col;
    if (parent == Type::Col) return false;
    if (isTableSection(parent)) return child == Type::Tr;
    if (parent == Type::Tr) return isTableCell(child);
    return !requiresDocumentParent(child);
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
  constexpr bool isOverlayType(Type type) { return type == Type::Portal || type == Type::Popup || type == Type::Dialog; }
  constexpr bool isPanelType(Type type) {
    return type == Type::Panel || type == Type::Toolbar || isSemanticContainer(type) || isOverlayType(type);
  }

  /// Constraint snapshot. Unknown means a custom validator has not been evaluated.
  enum class ValidationState { None, Unknown, Valid, Invalid };
  enum class RangeConstraintState { None, InRange, OutOfRange };
  constexpr ValidationState combineValidity(ValidationState a, ValidationState b) {
    if(a==ValidationState::Invalid||b==ValidationState::Invalid)return ValidationState::Invalid;
    if(a==ValidationState::Unknown||b==ValidationState::Unknown)return ValidationState::Unknown;
    return ValidationState::Valid;
  }

  /// Transient visual state for theme lookup.
  struct State {
      bool hovered{}, pressed{}, focused{}, disabled{}, checked{};
      /// Computed indicator and inclusive subtree states.
      bool focusVisible{}, focusWithin{};
      /// Authored editor semantics, independent of focus or validation callbacks.
      bool readOnly{}, required{}, placeholderShown{};
      /// Retained open, popover and modal presentation state.
      bool open{}, popoverOpen{}, modal{};
      ValidationState validation{};
      bool validationInteracted{};
      RangeConstraintState rangeConstraint{};
      /// Inclusive CSS pointer designation/activation, not theme hover/capture.
      bool cssHovered{}, cssActive{};
      /// Default submit/checkedness, group indeterminacy or explicit unknown state.
      bool defaultControl{}, indeterminate{};
  };

  enum class ButtonRole { Action, Submit, Reset };

  /// Inclusive finite numeric bounds and keyboard increment.
  struct Range {
      double minimum = 0, maximum = 100, step = 1;
      bool operator==(const Range&) const = default;
  };
}  // namespace ladybyte::ui
