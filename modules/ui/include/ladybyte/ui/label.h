#pragma once
#if defined(LB_UI_WEB) || defined(LB_UI_IOS) || defined(LB_UI_APPKIT)
  #include <ladybyte/ui/detail/portable_widgets.h>
#else
#include <ladybyte/ui/element.h>

#include <utility>

namespace ladybyte::ui {
  class LB_UI_API Label : public Element {
    public:
      explicit Label(std::string text = {})
        : Element(Type::Label) {
        setText(std::move(text));
      }
      void setLabelFor(std::string target) { labelFor_ = std::move(target); }
      const std::string& labelFor() const { return labelFor_; }
      bool onEvent(const Input&) override;
      bool activateAssociation();
    private:
      std::string labelFor_;
  };
}  // namespace ladybyte::ui
#endif  // LB_UI_WEB || LB_UI_IOS || LB_UI_APPKIT
