#pragma once
#include <ladybyte/ui/popup.h>

namespace ladybyte::ui::detail {
  /// Focus stays on the field while its popup previews an uncommitted value.
  class LB_UI_API Picker : public Element {
    public:
      bool isOpen() const {
        return popup_.isOpen();
      }

      void arrange(Rect) override;
      bool onEvent(const Input&) override;
      void paint(graphics::Canvas&) const override;

    protected:
      Picker(Type, int columns, int rows);
      virtual void resetPreview() = 0;
      virtual void commit() = 0;
      virtual bool navigate(std::uint32_t key) = 0;
      virtual void pick(int cell) = 0;
      virtual void drawGrid(graphics::Canvas&) const = 0;
      virtual void drawValue(graphics::Canvas&, Rect) const = 0;
      Rect cell(int index) const;
      void mark(graphics::Canvas&, int index) const;

      void accept() {
        popup_.dismiss(DismissReason::Selection);
        commit();
      }

    private:
      Portal* controlPopup() override {
        return &popup_;
      }

      detail::ControlPopup popup_;
      int columns_, rows_;
      float height_{};
  };
}  // namespace ladybyte::ui::detail
