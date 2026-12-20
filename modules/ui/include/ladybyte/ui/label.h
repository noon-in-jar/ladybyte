#pragma once
#include <ladybyte/ui/element.h>

#include <utility>

namespace ladybyte::ui {
  class LB_UI_API Label : public Element {
    public:
      explicit Label(std::string text = {})
        : Element(Type::Label) {
        setText(std::move(text));
      }
  };
}  // namespace ladybyte::ui
