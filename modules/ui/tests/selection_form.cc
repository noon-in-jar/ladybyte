#include "selection_form.h"
#include <catch2/catch_test_macros.hpp>

TEST_CASE("Shared LBX dropdown uses committed selection and preserves focus") {
  using namespace ladybyte::ui;
  Context context;
  SelectionForm form;
  declarative::mount<SelectionForm>(context, form);
  context.resize({450, 450});
  context.layout();
  REQUIRE(context.focusManager().focusNext());
  auto* combo = dynamic_cast<ComboBox*>(context.focusManager().focused());
  REQUIRE(combo);
  CHECK(combo->id() == "selection_combo");
  CHECK(combo->selectedIndex() == 1);
  CHECK(combo->items().at(1) == "音楽 🎵");
  context.dispatchEvent(Input{Action::KeyDown, {}, 0x40000051}); // Down
  context.update();
  CHECK(form.selected.get() == 2);
  CHECK(form.changes.get() == 1);
  form.selected.set(0);
  context.update();
  CHECK(combo->selectedIndex() == 0);
  CHECK(form.changes.get() == 1);
  form.wide.set(true);
  context.update();
  CHECK(context.focusManager().focused() == combo);
  form.selected.set(1);
  context.update();
  form.reduced.set(true);
  context.update();
  CHECK(combo->items().size() == 1);
  CHECK(combo->selectedIndex() == -1);
  CHECK(form.changes.get() == 1);
  REQUIRE(context.focusManager().focusNext());
  auto* select = dynamic_cast<Select*>(context.focusManager().focused());
  REQUIRE(select);
  CHECK(select->selectedIndex() == -1);
  context.dispatchEvent(Input{Action::KeyDown, {}, 0x40000051});
  context.update();
  CHECK(form.selectedOther.get() == 0);
}

TEST_CASE("Imperative dropdown options stay out of layout and assignments are silent") {
  using namespace ladybyte::ui;
  Context context;
  auto& panel = context.createElement<Panel>();
  auto& combo = panel.createElement<ComboBox>(std::vector<std::string>{"One","Two","Three"});
  auto& below = panel.createElement<Label>("Below dropdown");
  combo.setSelectedIndex(1);
  context.resize({300, 240});
  context.layout();
  const auto bounds = below.bounds();
  int changes = 0;
  auto connection = combo.events.subscribe<SelectionChanged>([&](const auto&) { ++changes; });
  REQUIRE(combo.requestFocus());
  context.dispatchEvent(Input{Action::KeyDown, {}, 13});
  REQUIRE(combo.isOpen());
  context.layout();
  CHECK(below.bounds().x == bounds.x);
  CHECK(below.bounds().y == bounds.y);
  CHECK(below.bounds().width == bounds.width);
  CHECK(below.bounds().height == bounds.height);
  context.dispatchEvent(Input{Action::KeyDown, {}, 0x40000051});
  CHECK(combo.selectedIndex() == 1);
  CHECK(changes == 0);
  context.dispatchEvent(Input{Action::KeyDown, {}, 27});
  CHECK_FALSE(combo.isOpen());
  CHECK(changes == 0);
  combo.setItems({"New one"});
  CHECK(combo.selectedIndex() == -1);
  CHECK(changes == 0);
  CHECK_THROWS_AS(combo.setSelectedIndex(2), std::out_of_range);
  CHECK_THROWS_AS(combo.setItems({std::string("x\0y",3)}), std::invalid_argument);
  CHECK_THROWS_AS(combo.setItems({"\xff"}), std::invalid_argument);
  CHECK(combo.items() == std::vector<std::string>{"New one"});
  combo.setSelectedIndex(0);
  CHECK(changes == 0);
}
