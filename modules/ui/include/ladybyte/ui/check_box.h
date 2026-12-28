#pragma once
#if defined(LB_UI_WEB) || defined(LB_UI_IOS) || defined(LB_UI_APPKIT)
  #include <ladybyte/ui/detail/portable_widgets.h>
#else
#include <ladybyte/ui/element.h>
#include <ladybyte/ui/toggle_model.h>

namespace ladybyte::ui {
  /// Shared activation and caption layout for binary controls.
  class LB_UI_API Toggle : public Element, public detail::ToggleModel {
    public:
      using ChangeEvent = CheckedChanged;

      bool checked() const override {
        return detail::ToggleModel::checked();
      }

      using detail::ToggleModel::setChecked;
      void paint(graphics::Canvas&) const override;
      bool onEvent(const Input&) override;

    protected:
      Toggle(Type, std::string, bool);
      Size measureContent(Size, text::TextLayoutEngine&) override;

    private:
      void checkedChanged() override {
        // Radio-group state may affect a peer in a different component scope.
        if(widgetType()==Type::RadioButton)invalidateLayout();
        else invalidateAttributeChange();
      }
  };

  /// Independent binary choice with optional mixed presentation.
  class CheckBox final : public Toggle {
    public:
      explicit CheckBox(std::string text = {}, bool checked = false)
        : Toggle(Type::CheckBox, std::move(text), checked) {
      }
      /// Authored default is independent of live checkedness and silent.
      bool defaultChecked() const { return defaultChoice(); }
      void setDefaultChecked(bool value) { setDefaultChoice(value); }
      /// Independent mixed presentation; checkedness remains observable.
      bool indeterminate() const { return mixed(); }
      void setIndeterminate(bool value) { setMixed(value); }
  };
}  // namespace ladybyte::ui
#endif  // LB_UI_WEB || LB_UI_IOS || LB_UI_APPKIT
