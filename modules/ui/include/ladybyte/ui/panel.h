#pragma once
#if defined(LB_UI_WEB) || defined(LB_UI_IOS) || defined(LB_UI_APPKIT)
  #include <ladybyte/ui/detail/portable_widgets.h>
#else
#include <ladybyte/ui/element.h>

#include <concepts>
#include <utility>

namespace ladybyte::ui {
  class ScrollBar;
  /// Owns and arranges children along one axis.
  class LB_UI_API Panel : public Element, public detail::ChildOwner<Panel, Element> {
      friend class detail::ChildOwner<Panel, Element>;
      friend class Context;
      friend class Element;
      friend class FocusManager;
      friend class RadioButton;
      friend class Tooltip;

    public:
      /// Choose stacking direction and spacing between visible children.
      explicit Panel(Orientation orientation = Orientation::Vertical, float spacing = 0);

      ~Panel() override;
      using detail::ChildOwner<Panel, Element>::add;
      Orientation orientation() const { return orientation_; }
      /// Reflow attached children without replacing or detaching them.
      void setOrientation(Orientation);

      /// Transfer a non-null detached child and borrow the inserted element.
      Element& add(std::unique_ptr<Element>&&);
      /// Transfer a direct child out of the panel or return null. Defer until dispatch ends.
      std::unique_ptr<Element> remove(Element&);
      /// Move an attached child to a final zero-based index without detaching it.
      void moveChild(Element&, std::size_t index);
      std::vector<Element*> childElements() const;
      void arrange(Rect) override;
      void paint(graphics::Canvas&) const override;

    protected:
      Size measureContent(Size, text::TextLayoutEngine&) override;
      Element* hit(Vec2) override;
      Element* cssHit(Vec2) override;
      Rect content() const override;
      void attach(Context*) override;

    private:
      void checkOwnership() const;
      void checkChild(const Element*) const;
      struct ScrollLayout {
          ScrollBar* vertical{};
          ScrollBar* horizontal{};
          float width{}, height{};
          Size gutters{};
      };
      bool windowRoot() const;
      Size measureChildren(Size, text::TextLayoutEngine&, SizeReference);
      std::size_t tableTracks_ = 1;
      ScrollLayout scrollLayout(Size extent, Rect full, Rect trackArea, const Style&) const;
      Size gutters_{};
      std::size_t markerOrdinal_{}, markerCount_{};
      float listGutter_{};
      std::optional<float> measuredPercentGap_;
      text::TextLayout markerLayout_;
      // Measured presentation boxes, never added to children_ or FocusManager.
      struct GeneratedBox {
          text::TextLayout layout;
          Size desired{};
          Rect bounds{};
          Constraints limits{};
          Insets padding{};
          bool present{};
      };
      std::array<GeneratedBox,2> generatedBoxes_;

      std::unique_ptr<ScrollBar> autoHorizontal_, autoVertical_;
      ScrollBar* automaticBar(Orientation);
      Orientation orientation_;
      float spacing_;
      std::vector<std::unique_ptr<Element>> children_;
  };
}  // namespace ladybyte::ui
#endif  // LB_UI_WEB || LB_UI_IOS || LB_UI_APPKIT
