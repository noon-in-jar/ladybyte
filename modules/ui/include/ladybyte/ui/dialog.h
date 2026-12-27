#pragma once
#if defined(LB_UI_WEB) || defined(LB_UI_IOS) || defined(LB_UI_APPKIT)
#include <ladybyte/ui/detail/portable_overlay.h>
#else
#include <ladybyte/ui/popup.h>

namespace ladybyte::ui {
  /// In-context dialog. Nonmodal until setModal(true). No native window is created.
  class Dialog final : public Popup {
    public:
      /// Center the panel and keep outside clicks from closing it by default.
      Dialog() {
        type_ = Type::Dialog;
        placement_ = Placement::Center;
        outside_ = false;
        focusOnOpen_ = true;
      }

      /// Restrict input and traversal to this dialog and its descendants.
      void setModal(bool value) {
        modal_ = value;
        setTrap(value);
        invalidateLayout();
      }

      bool modal() const override {
        return modal_;
      }

      /// Close with an application-defined result. Dismissal leaves it empty.
      void finish(int code) {
        if (isOpen()) {
          result_ = code;
          dismiss(DismissReason::Selection);
        }
      }

      /// Result of this presentation, reset at the next opening.
      std::optional<int> result() const {
        return result_;
      }

    protected:
      void opening() override {
        result_.reset();
      }

    private:
      bool modal_{};
      std::optional<int> result_;
  };
}  // namespace ladybyte::ui

#endif
