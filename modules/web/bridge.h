#pragma once
#include <ladybyte/ui/contract.h>
#include <functional>

namespace ladybyte::ui { class Element; class Panel; class Slider; }

namespace ladybyte::ui::web_detail {
  // Both imperative and declarative backend adapters use this one bridge and
  // handle allocator. DOM handles are never reused during a module's lifetime.
  void apply(int id, const char* operation, const std::string& data = {}, double number = 0);
  int createWidget(Type);
  void removeWidget(int) noexcept;
  bool hasDeclarativeRoot();
  bool hasImperativeRoot();
  void clearImperativeRoot();
  void dispatchWidgetEvent(int id, int event, double value);
  int mountDeclarativeWidget(Element&);
  void placeDeclarativeWidget(Element&, Panel*, std::size_t);
  void observeSlider(Slider&, std::function<void(int, const ValueChanged&)>);
  bool hasImage(const std::string&);
  bool selectOpen(int id);
  std::string readDomText(int);
  std::size_t countGraphemes(std::string_view);
}
