#pragma once
#include <ladybyte/ui/contract.h>

namespace ladybyte::ui::detail {
  /// One model for independent toggles and exclusive radio activation.
  class ToggleModel {
    public:
      virtual ~ToggleModel() = default;
      bool checked() const { return checked_; }

      /// Programmatic changes, including radio peer exclusion, are silent.
      void setChecked(bool value) {
        if (value) excludePeers();
        if (checked_ != value) {
          checked_ = value;
          checkedChanged();
        }
      }

    protected:
      explicit ToggleModel(bool checked = false) : checked_(checked),defaultChoice_(checked) {}
      // Initial/default checkedness is independent of the live boolean.
      bool defaultChoice() const { return defaultChoice_; }
      void setDefaultChoice(bool value) {
        if(defaultChoice_==value)return;
        defaultChoice_=value;
        checkedChanged();
      }
      // Mixed is an independent presentation/form state on CheckBox.
      // Assigning checkedness is silent and does not clear it; genuine
      // activation clears mixed and toggles checkedness in one update.
      bool mixed() const { return mixed_; }
      void setMixed(bool value) {
        if(mixed_==value)return;
        mixed_=value;
        checkedChanged();
      }
      bool activate(bool radio) {
        const bool next = radio || !checked_;
        if (next == checked_) return false;
        mixed_=false;
        setChecked(next);
        return true;
      }

      virtual void excludePeers() {}
      virtual void checkedChanged() = 0;

    private:
      bool checked_{},mixed_{},defaultChoice_{};
  };

  /// Group names are scoped to direct logical siblings by the renderer.
  class RadioGroupModel {
    public:
      virtual ~RadioGroupModel() = default;
      const std::string& group() const { return group_; }
      void setGroup(std::string name) {
        group_ = std::move(name);
        groupChanged();
      }

    protected:
      template<class Radio>
      static void excludePeer(Radio& self, Radio* peer) {
        if (peer && peer != &self && peer->group() == self.group())
          peer->setChecked(false);
      }

    private:
      virtual void groupChanged() = 0;
      std::string group_;
  };
}
