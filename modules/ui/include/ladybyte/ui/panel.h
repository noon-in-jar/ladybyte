#pragma once
#include <ladybyte/ui/element.h>

#include <concepts>
#include <utility>

namespace ladybyte::ui {
  /// Owns and arranges children along one axis.
  class LB_UI_API Panel : public Element {
      friend class Context;
      friend class FocusManager;
      friend class RadioButton;
      friend class Tooltip;

    public:
      /// Choose stacking direction and spacing between visible children.
      explicit Panel(Orientation orientation = Orientation::Vertical, float spacing = 0);

      /// Construct an owned child and borrow it until destruction.
      template <std::derived_from<Element> T, typename... Args>
      T& createElement(Args&&... args) {
        auto child = std::make_unique<T>(std::forward<Args>(args)...);
        auto& result = *child;
        add(std::move(child));
        return result;
      }

      /// Transfer a non-null detached child and borrow the inserted element.
      template <std::derived_from<Element> T>
      Element& add(std::unique_ptr<T>&& child) {
        checkChild(child.get());
        return add(std::unique_ptr<Element>(std::move(child)));
      }

      /// Transfer a non-null detached child and borrow the inserted element.
      Element& add(std::unique_ptr<Element>&&);
      /// Transfer a direct child out of the panel or return null. Defer until dispatch ends.
      std::unique_ptr<Element> remove(Element&);
      /// Move an attached child to a final zero-based index without detaching it.
      void moveChild(Element&, std::size_t index);
      void arrange(Rect) override;
      void paint(graphics::Canvas&) const override;

    protected:
      Size measureContent(Size, text::TextLayoutEngine&) override;
      Element* hit(Vec2) override;
      Rect content() const override;
      void attach(Context*) override;

    private:
      void checkOwnership() const;
      void checkChild(const Element*) const;
      Size gutters_{};
      Orientation orientation_;
      float spacing_;
      std::vector<std::unique_ptr<Element>> children_;
  };
}  // namespace ladybyte::ui
