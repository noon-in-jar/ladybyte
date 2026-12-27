#pragma once
#include <ladybyte/ui/panel.h>
#include <ladybyte/ui/label.h>
#include <ladybyte/ui/separator.h>
#include <ladybyte/ui/button.h>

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

  /// Disclosure retains its closed body, including application state and bindings.
  class Details final : public Panel {
    public:
      explicit Details(bool open = false) { type_=Type::Details; setOpen(open); }
      bool isOpen() const { return disclosureOpen(); }
      void setOpen(bool open) { setDisclosureOpen(open); }
      /// User activation: emit one event for a changed state.
      void toggle() {
        auto alive=lifetime();
        const auto open=!isOpen();
        setOpen(open);
        if(!alive.expired() && isOpen()==open) events.publish(DisclosureChanged(open));
      }
  };

  /// First child of Details; shares button keyboard and activation behavior.
  class Summary final : public Button {
    public:
      explicit Summary(std::string text = {}) : Button(std::move(text)) { type_=Type::Summary; }
      void activateButton() override {
        if (!effectivelyVisible()) return;
        for(auto* p=static_cast<Element*>(this);p;p=p->parent()) if(!p->ownEnabled()) return;
        if(auto* details=dynamic_cast<Details*>(parent())) {
          auto alive=lifetime();
          details->toggle();
          if(!alive.expired()) clicked.publish(Clicked{});
        }
      }
#if !defined(LB_UI_WEB) && !defined(LB_UI_IOS) && !defined(LB_UI_APPKIT)
      void paint(graphics::Canvas& canvas) const override {
        Button::paint(canvas);
        const auto area=Element::content();
        auto s=style();
        const bool rtl=s.direction==Direction::RightToLeft;
        float center=rtl?area.x+area.width-7:area.x+7;
        float mid=area.y+area.height/2;
        graphics::Paint ink{s.foreground,1.4f};
        if(parent() && parent()->disclosureOpen()) {
          canvas.drawLine({center-4,mid-2},{center,mid+2},ink);
          canvas.drawLine({center,mid+2},{center+4,mid-2},ink);
        } else {
          const float d=rtl?-1.f:1.f;
          canvas.drawLine({center-2*d,mid-4},{center+2*d,mid},ink);
          canvas.drawLine({center+2*d,mid},{center-2*d,mid+4},ink);
        }
      }
    protected:
      Size measureContent(Size max,text::TextLayoutEngine& text) override {
        max.width=std::max(0.f,max.width-16.f);
        auto result=Element::measureContent(max,text);
        return {result.width+16.f,std::max(12.f,result.height)};
      }
      Rect content() const override {
        auto area=Element::content();
        const auto gap=std::min(area.width,16.f);
        if(style().direction!=Direction::RightToLeft) area.x+=gap;
        area.width-=gap;
        return area;
      }
#endif
  };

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
