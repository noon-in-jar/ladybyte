#pragma once
#include <ladybyte/ui/element.h>

namespace ladybyte::ui {
  /// User activation changed a toggle. Programmatic setters are silent.
  struct CheckedChanged final : core::Event {
      explicit CheckedChanged(bool checked)
        : checked(checked) {
      }

      bool checked;
  };

  /// Shared activation and caption layout for binary controls.
  class LB_UI_API Toggle : public Element {
    public:
      using ChangeEvent = CheckedChanged;

      bool checked() const override {
        return checked_;
      }

      void setChecked(bool);
      void paint(graphics::Canvas&) const override;
      bool onEvent(const Input&) override;

    protected:
      Toggle(Type, std::string, bool);
      Size measureContent(Size, text::TextLayoutEngine&) override;

      virtual void excludePeers() {
      }

    private:
      bool checked_{};
  };

  /// Independent binary choice.
  class CheckBox final : public Toggle {
    public:
      explicit CheckBox(std::string text = {}, bool checked = false)
        : Toggle(Type::CheckBox, std::move(text), checked) {
      }
  };
}  // namespace ladybyte::ui
