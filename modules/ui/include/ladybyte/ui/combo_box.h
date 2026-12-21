#pragma once
#include <ladybyte/ui/element.h>
#include <ladybyte/ui/popup.h>

namespace ladybyte::ui {
  /// Index chosen by the user.
  struct SelectionChanged final : core::Event {
      explicit SelectionChanged(int index)
        : index(index) {
      }

      int index;
  };

  /// Single selection from owned labels. The focused element owns its popup.
  class LB_UI_API ComboBox : public Element {
      detail::ControlPopup floating_;

      Portal* controlPopup() override {
        return &floating_;
      }

    public:
      using ChangeEvent = SelectionChanged;

      explicit ComboBox(std::vector<std::string> items = {})
        : ComboBox(Type::ComboBox, std::move(items)) {
      }

    private:
      friend class Select;
      ComboBox(Type type, std::vector<std::string> items)
        : Element(type) {
        floating_.draw = [this](graphics::Canvas& c) {
          paintPopup(c);
        };
        setItems(std::move(items));
      }

    public:
      const std::vector<std::string>& items() const {
        return items_;
      }

      /// Keep the selected index if available, otherwise clear it.
      void setItems(std::vector<std::string>);

      int selectedIndex() const {
        return selected_;
      }

      /// Select silently. -1 clears. Other invalid indices throw out_of_range.
      void setSelectedIndex(int);

      bool isOpen() const {
        return floating_.isOpen();
      }

      bool onEvent(const Input&) override;
      void arrange(Rect) override;
      void paint(graphics::Canvas&) const override;

    protected:
      Size measureContent(Size, text::TextLayoutEngine&) override;

    private:
      void highlight(int);
      void choose(int);
      void paintPopup(graphics::Canvas&) const;
      std::vector<std::string> items_;
      std::vector<text::TextLayout> labels_;
      int selected_ = -1, highlight_ = 0, first_ = 0, rows_ = 0;

      float rowHeight_ = 0;
  };
}  // namespace ladybyte::ui
