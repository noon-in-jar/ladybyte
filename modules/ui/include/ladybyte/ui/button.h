#pragma once
#if defined(LB_UI_WEB) || defined(LB_UI_IOS) || defined(LB_UI_APPKIT)
  #include <ladybyte/ui/detail/portable_widgets.h>
#else
#include <ladybyte/ui/label.h>

namespace ladybyte::ui {
  /// Interactive label activated by pointer release, Space or Enter.
  class LB_UI_API Button : public Label, public detail::ButtonEvents {
    public:
      explicit Button(std::string text)
        : Label(std::move(text)) {
        type_ = Type::Button;
      }

      bool interactive() const override {
        return true;
      }

      bool onEvent(const Input&) override;
      void setRole(ButtonRole role) { if(role_!=role){role_=role;invalidateLayout();} }
      ButtonRole role() const { return role_; }
      virtual void activateButton();
    private:
      ButtonRole role_ = ButtonRole::Action;
  };
}  // namespace ladybyte::ui
#endif  // LB_UI_WEB || LB_UI_IOS || LB_UI_APPKIT
