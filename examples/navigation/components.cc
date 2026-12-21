#include <catch2/catch_test_macros.hpp>
#include <components.lbxh>

using namespace navigation;
namespace ui = ladybyte::ui;

TEST_CASE("A modal drawer owns focus until Escape restores its launcher") {
  ui::Context context;
  context.resize({400, 300});
  State<bool> open{false};
  ElementRef<ui::Button> launcher, inside;
  setContent(context,
    Panel(Button("Open").ref(launcher),
      NavigationDrawer({open, {0, 0, 160, 300}}, Button("Profile").ref(inside))));
  REQUIRE(launcher.get()->requestFocus());
  open.set(true);
  context.update();
  REQUIRE(inside.get()->isFocused());
  CHECK_FALSE(launcher.get()->requestFocus());
  CHECK(context.dispatchEvent(ui::Input{ui::Action::KeyDown, {}, 27}));
  context.update();
  CHECK_FALSE(open.get());
  CHECK(launcher.get()->isFocused());
}

TEST_CASE("Pagination changes local state and skips disabled boundary controls") {
  ui::Context context;
  State<int> page{1};
  setContent(context, Pagination({page, 5, 1}));
  REQUIRE(context.focusManager().focusNext());
  CHECK(context.focusManager().focused()->text() == "2");
  REQUIRE(context.dispatchEvent(ui::Input{ui::Action::KeyDown, {}, 13}));
  CHECK(page.get() == 2);
}

TEST_CASE("Tab headers activate on keyboard focus and avoid appending history") {
  auto n = std::make_shared<ui::NavigationController>();
  for (auto id : {"a", "b", "c"}) {
    n->add(id, {[](auto& entry) {
      return Label(entry.destination);
    }});
  }
  REQUIRE(n->push("a"));
  ui::Context context;
  setContent(context, TabView({n, {{"a", "A"}, {"b", "B", true}, {"c", "C"}}, false, true}));
  REQUIRE(context.focusManager().focusNext());
  REQUIRE(context.focusManager().focusNext());
  context.update();
  CHECK(n->current()->destination == "c");
  CHECK_FALSE(n->canGoBack());
  CHECK(context.focusManager().focused()->text() == "C");
}
