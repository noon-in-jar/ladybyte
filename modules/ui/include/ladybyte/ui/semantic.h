#pragma once
#include <ladybyte/ui/panel.h>
#include <ladybyte/ui/label.h>
#include <ladybyte/ui/separator.h>

namespace ladybyte::ui {
  /// Native semantic container. Ownership and the current stacking layout are
  /// inherited from Panel; tag identity is independent of visual appearance.
  template <Type K> requires (isSemanticContainer(K))
  class SemanticContainer final : public Panel {
    public:
      explicit SemanticContainer(Orientation axis = (K == Type::Span || K == Type::Tr)
          ? Orientation::Horizontal : Orientation::Vertical, float spacing = 0)
        : Panel(axis, spacing) { type_ = K; }
  };

  using Div = SemanticContainer<Type::Div>;
  using Span = SemanticContainer<Type::Span>;
  using Address = SemanticContainer<Type::Address>;
  using Article = SemanticContainer<Type::Article>;
  using Aside = SemanticContainer<Type::Aside>;
  using Footer = SemanticContainer<Type::Footer>;
  using Header = SemanticContainer<Type::Header>;
  using Hgroup = SemanticContainer<Type::Hgroup>;
  using Main = SemanticContainer<Type::Main>;
  using Nav = SemanticContainer<Type::Nav>;
  using Section = SemanticContainer<Type::Section>;
  using Search = SemanticContainer<Type::Search>;
  using Figure = SemanticContainer<Type::Figure>;
  using Figcaption = SemanticContainer<Type::Figcaption>;
  /// Logical document root of the current UI Context, not an OS window factory.
  using Window = SemanticContainer<Type::Window>;
  using Body = SemanticContainer<Type::Body>;
  using Fieldset = SemanticContainer<Type::Fieldset>;

  using Ul = SemanticContainer<Type::Ul>;
  using Ol = SemanticContainer<Type::Ol>;
  using Li = SemanticContainer<Type::Li>;
  // Menu is already the native command-menu API; ListMenu represents HTML menu.
  using ListMenu = SemanticContainer<Type::ListMenu>;
  using Dl = SemanticContainer<Type::Dl>;
  using Dt = SemanticContainer<Type::Dt>;
  using Dd = SemanticContainer<Type::Dd>;
  using Table = SemanticContainer<Type::Table>;
  using Caption = SemanticContainer<Type::Caption>;
  using Colgroup = SemanticContainer<Type::Colgroup>;
  using Col = SemanticContainer<Type::Col>;
  using Thead = SemanticContainer<Type::Thead>;
  using Tbody = SemanticContainer<Type::Tbody>;
  using Tfoot = SemanticContainer<Type::Tfoot>;
  using Tr = SemanticContainer<Type::Tr>;
  using Th = SemanticContainer<Type::Th>;
  using Td = SemanticContainer<Type::Td>;

  template <Type K> requires (isSemanticText(K))
  class TextBlock final : public Label {
    public:
      explicit TextBlock(std::string text = {}) : Label(std::move(text)) { type_ = K; }
#if !defined(LB_UI_WEB) && !defined(LB_UI_IOS) && !defined(LB_UI_APPKIT)
      bool interactive() const override { return hasInlineLinks(); }
#endif
  };
  using H1 = TextBlock<Type::H1>;
  using H2 = TextBlock<Type::H2>;
  using H3 = TextBlock<Type::H3>;
  using H4 = TextBlock<Type::H4>;
  using H5 = TextBlock<Type::H5>;
  using H6 = TextBlock<Type::H6>;
  using P = TextBlock<Type::P>;
  using Pre = TextBlock<Type::Pre>;
  using Blockquote = TextBlock<Type::Blockquote>;
  using Legend = TextBlock<Type::Legend>;
  using Output = TextBlock<Type::Output>;

  /// An empty line in a native vertical stack; the DOM projects a real br.
  class Br final : public Label {
    public:
      Br() : Label(" ") { type_ = Type::Br; }
#if !defined(LB_UI_WEB) && !defined(LB_UI_IOS) && !defined(LB_UI_APPKIT)
      bool interactive() const override { return false; }
#endif
  };

  /// A horizontal rule with the identity of the HTML hr element.
  class Hr final : public Separator {
    public:
      Hr() : Separator(Orientation::Horizontal) { type_ = Type::Hr; }
  };

}  // namespace ladybyte::ui
