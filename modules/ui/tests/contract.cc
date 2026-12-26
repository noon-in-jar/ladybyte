#include <ladybyte/ui/contract.h>

#include <concepts>
#include <limits>
#include <string>

using namespace ladybyte;

static_assert(std::same_as<ui::Size, core::Size<float>>);
static_assert(std::same_as<ui::Insets, core::Insets<float>>);
static_assert(std::derived_from<ui::Clicked, core::Event>);
static_assert(std::derived_from<ui::TextChanged, core::Event>);
static_assert(std::derived_from<ui::Submitted, core::Event>);
static_assert(std::derived_from<ui::ValueChanged, core::Event>);

int main() {
  const ui::Box box;
  const ui::Range range;
  const ui::ValueChanged value{42};
  const ui::TextChanged text{"Username"};
  const ui::Submitted submit{"Username"};
  return box.align == ui::Align::Stretch &&
    box.limits.min == ui::Size{} &&
    box.limits.max == ui::Size{ui::unbounded, ui::unbounded} &&
    range == ui::Range{0, 100, 1} && value.value == 42 &&
    text.value == submit.value && text.value == "Username"
    ? 0 : 1;
}
