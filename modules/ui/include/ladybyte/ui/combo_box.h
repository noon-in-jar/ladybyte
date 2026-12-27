#pragma once
#if defined(LB_UI_WEB) || defined(LB_UI_IOS) || defined(LB_UI_APPKIT)
  #include <ladybyte/ui/detail/portable_widgets.h>
#else
#include <ladybyte/ui/element.h>
#include <ladybyte/ui/detail/row_text.h>
#include <ladybyte/ui/detail/virtual_rows.h>
#include <ladybyte/ui/selection_model.h>
#include <ladybyte/ui/popup.h>

namespace ladybyte::ui {
  /// Single selection from owned labels. The focused element owns its popup.
  class LB_UI_API ComboBox : public Element, public detail::SelectionModel {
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
      void itemsChanging(const std::vector<std::string>&, int) override;
      void selectionChanging(int) override;
      detail::RowText text_;
      Size measured_{};
      detail::RowViewport viewport_;
      mutable detail::RecycledRows<text::TextLayout> labels_;
      mutable std::optional<text::TextLayout> selected_;
      mutable int selectedLayout_ = -1;
      int highlight_ = 0, rows_ = 0;

      float rowHeight_ = 0;
  };
}  // namespace ladybyte::ui
#endif  // LB_UI_WEB || LB_UI_IOS || LB_UI_APPKIT
