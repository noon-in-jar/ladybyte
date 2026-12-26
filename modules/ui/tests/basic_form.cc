#include "basic_form.h"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("Shared LBX basic widgets retain keys and update typed handlers") {
  using namespace ladybyte::ui;
  Context context;
  BasicForm form;
  declarative::setContent(context, declarative::Component<BasicForm>(form));
  context.resize({400, 200});
  context.layout();
  REQUIRE(context.focusManager().focusNext());
  auto* first = dynamic_cast<Button*>(context.focusManager().focused());
  REQUIRE(first);
  REQUIRE(first->id() == "basic_row1");
  auto* parent = dynamic_cast<Panel*>(first->parent());
  REQUIRE(parent);
  REQUIRE(parent->id() == "basic_rows");
  CHECK(dynamic_cast<Panel*>(parent->parent()));
  const auto life = first->lifetime();
  auto activate = [&] {
    context.dispatchEvent(Input{Action::KeyDown, {}, 13});
    context.update();
  };
  activate();
  CHECK(form.count.get() == 1);
  form.mode.set(2);
  form.reverse.set(true);
  context.update();
  CHECK(context.focusManager().focused() == first);
  CHECK(first->parent() == parent);
  CHECK_FALSE(life.expired());
  activate();
  CHECK(form.count.get() == 3);
  form.mode.set(0);
  context.update();
  activate();
  CHECK(form.count.get() == 3);
  form.mode.set(1);
  form.enabled.set(false);
  context.update();
  CHECK(first->state().disabled);
  activate();
  CHECK(form.count.get() == 3);
  form.enabled.set(true);
  form.visible.set(false);
  context.update();
  CHECK(context.focusManager().focused() != first);
  form.visible.set(true);
  form.includeFirst.set(false);
  context.update();
  CHECK(life.expired());
  form.includeFirst.set(true);
  context.update();
  context.layout();
  REQUIRE(context.focusManager().focusNext());
  auto* newButton = dynamic_cast<Button*>(context.focusManager().focused());
  REQUIRE(newButton);
  CHECK(newButton->parent()->id() == "basic_rows");
  declarative::unmount(context);
  auto& root = context.createElement<Panel>();
  CHECK(root.parent() == nullptr);
}
