#pragma once
#if defined(LB_UI_WEB) || defined(LB_UI_IOS) || defined(LB_UI_APPKIT)
  #include <ladybyte/ui/detail/portable_widgets.h>
#else
#include <ladybyte/ui/check_box.h>

namespace ladybyte::ui {
  /// At most one checked radio per group among direct siblings.
  class LB_UI_API RadioButton final : public Toggle, public detail::RadioGroupModel {
    public:
      explicit RadioButton(std::string text = {}, bool checked = false)
        : Toggle(Type::RadioButton, std::move(text), checked) {
      }

      /// Authored default is independent of live checkedness and silent.
      bool defaultChecked() const { return defaultChoice(); }
      void setDefaultChecked(bool value) { setDefaultChoice(value); }

    private:
      void attach(Context*) override;
      void excludePeers() override;
      void groupChanged() override;
  };
}  // namespace ladybyte::ui
#endif  // LB_UI_WEB || LB_UI_IOS || LB_UI_APPKIT
