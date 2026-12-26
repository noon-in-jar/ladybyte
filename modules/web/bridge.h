#pragma once
#include <ladybyte/ui/contract.h>

namespace ladybyte::ui { class TextInput; }

namespace ladybyte::ui::web_detail {
  // Both imperative and declarative backend adapters use this one bridge and
  // handle allocator. DOM handles are never reused during a module's lifetime.
  void apply(int id, const char* operation, const std::string& data = {}, double number = 0);
  int createWidget(Type);
  void removeWidget(int) noexcept;
  bool hasDeclarativeRoot();
  bool hasImperativeRoot();
  void clearImperativeRoot();
  bool dispatchImperative(int id, int event);
  int mountDeclarativeText(TextInput&);
  std::string readDomText(int);
  std::size_t countGraphemes(std::string_view);
}
