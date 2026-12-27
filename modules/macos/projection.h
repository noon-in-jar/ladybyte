#pragma once
#include <ladybyte/ui/contract.h>

namespace ladybyte::ui::appkit_detail {
  // Initial native slice. Fail explicitly for widgets not projected yet.
  inline bool supports(Type type) {
    if (isOverlayType(type) || isSemanticContainer(type) || isTextBlock(type) || isRuleType(type)) return true;
    switch (type) {
      case Type::Element:
      case Type::Panel:
      case Type::Toolbar:
      case Type::Label:
      case Type::Button:
      case Type::FileInput:
      case Type::Summary:
      case Type::Canvas:
      case Type::Image:
      case Type::Picture:
      case Type::CheckBox:
      case Type::RadioButton:
      case Type::Switch:
      case Type::Slider:
      case Type::Meter:
      case Type::ProgressBar:
      case Type::SpinBox:
      case Type::TextInput:
      case Type::TextArea:
      case Type::ComboBox:
      case Type::Select:
      case Type::ColorPicker:
      case Type::DatePicker:
      case Type::Separator:
        return true;
      default:
        return false;
    }
  }
}  // namespace ladybyte::ui::appkit_detail
