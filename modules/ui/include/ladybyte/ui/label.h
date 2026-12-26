#pragma once
#ifdef LB_UI_WEB
  #include <ladybyte/ui/detail/web_widgets.h>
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
  };
}  // namespace ladybyte::ui
#endif  // LB_UI_WEB
