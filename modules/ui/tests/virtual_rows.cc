#include <ladybyte/ui.h>
#include <ladybyte/ui/detail/virtual_rows.h>
#include <ladybyte/ui/menu/menu_bar.h>
#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <memory>

using namespace ladybyte;
using namespace ladybyte::ui;

TEST_CASE("Virtual row geometry supports large fixed and variable lists") {
  detail::RowViewport rows;
  rows.fixed(10000, 25);
  rows.viewport(200);
  CHECK(rows.visible().size() == 8);
  rows.reveal(9999);
  CHECK(rows.visible().first == 9992);
  CHECK(rows.visible().end == 10000);
  CHECK(rows.at(rows.offset() + 1) == 9992);
  CHECK(rows.at(rows.total()) == 10000);
  rows.scrollTo(-10);
  CHECK(rows.offset() == 0);
  rows.variable({10, 25, 9, 20});
  rows.viewport(30);
  rows.scrollTo(12);
  CHECK(rows.visible().first == 1);
  CHECK(rows.visible().end == 3);
  CHECK(rows.at(35) == 2);
  rows.reveal(3);
  CHECK(rows.offset() == 34);
  CHECK(rows.visible().end == 4);
  rows.viewport(0);
  CHECK(rows.visible().size() == 0);
  rows.variable({});
  CHECK(rows.total() == 0);
  CHECK(rows.visible().size() == 0);
}

TEST_CASE("Row pool retains only viewport payloads and reuses overlapping identities") {
  detail::RecycledRows<std::unique_ptr<std::size_t>> pool;
  std::size_t made = 0;
  auto make = [&](auto i) {
    ++made;
    return std::make_unique<std::size_t>(i);
  };
  pool.retain({0, 8});
  for (std::size_t i = 0; i < 8; ++i) CHECK(*pool.get(i, make) == i);
  auto* reused = pool.get(4, make).get();
  pool.retain({1, 9});
  for (std::size_t i = 1; i < 9; ++i) CHECK(*pool.get(i, make) == i);
  CHECK(made == 9);
  CHECK(pool.get(4, make).get() == reused);
  pool.retain({2, 9});
  CHECK(pool.get(4, make).get() == reused);
  CHECK(pool.slots() == 7);
  pool.retain({9992, 10000});
  for (std::size_t i = 9992; i < 10000; ++i) CHECK(*pool.get(i, make) == i);
  CHECK(made == 17);
  CHECK(pool.slots() == 8);
  pool.clear();
  CHECK(pool.slots() == 0);
}

namespace {
  void click(Context& context, Vec2 p) {
    context.dispatchEvent(Input{Action::Down, p});
    context.dispatchEvent(Input{Action::Up, p});
  }

  std::size_t glyphRuns(Context& context) {
    graphics::DisplayList display;
    graphics::Canvas canvas(display);
    context.paint(canvas);
    return std::ranges::count_if(display.commands(), [](const auto& command) {
      return std::holds_alternative<graphics::DrawGlyphRun>(command);
    });
  }
}

TEST_CASE("Large dropdowns render a bounded visible range and select distant rows") {
  Context context;
  auto& panel = context.createElement<Panel>();
  auto& combo = panel.createElement<Select>();
  std::vector<std::string> items;
  for (int i = 0; i < 10000; ++i) items.push_back("Item " + std::to_string(i));
  combo.setItems(std::move(items));
  combo.setSelectedIndex(0);
  auto& below = panel.createElement<Button>("Below");
  context.resize({260, 260});
  context.layout();
  auto previous = below.bounds();
  auto b = combo.bounds();
  click(context, {b.x + 5, b.y + 5});
  REQUIRE(combo.isOpen());
  CHECK(glyphRuns(context) <= 10);
  context.dispatchEvent(Input{Action::KeyDown, {}, 0x4000004d});
  CHECK(glyphRuns(context) <= 10);
  CHECK(combo.selectedIndex() == 0);
  context.dispatchEvent(Input{Action::KeyDown, {}, 13});
  CHECK(combo.selectedIndex() == 9999);
  CHECK_FALSE(combo.isOpen());
  CHECK(below.bounds().y == previous.y);
  combo.setItems({"replacement"});
  CHECK(combo.selectedIndex() == -1);
  CHECK(glyphRuns(context) <= 2);
  combo.setSelectedIndex(0);
  CHECK(glyphRuns(context) <= 2);
  combo.setCss("font-size: 20px");
  CHECK(glyphRuns(context) <= 2);
}

TEST_CASE("Large native menus clip and scroll mixed rows without losing item identity") {
  Context context;
  auto& panel = context.createElement<Panel>();
  auto& bar = panel.createElement<MenuBar>();
  auto& menu = bar.addMenu("Items");
  for (int i = 0; i < 10000; ++i) {
    if (i % 10 == 0) menu.addSeparator();
    else menu.addItem("Row " + std::to_string(i));
  }
  auto& child = menu.addSubmenu("More");
  auto& action = child.addItem("Final");
  auto& last = menu.addItem("Last", MenuItemType::Checkable);
  int invoked = 0;
  auto connection = last.invoked.subscribe<MenuInvoked>([&](const auto& event) {
    CHECK(&event.item == &last);
    ++invoked;
  });
  int nested = 0;
  auto childConnection = action.invoked.subscribe<MenuInvoked>([&](const auto&) { ++nested; });
  auto& below = panel.createElement<Button>("Below");
  context.resize({500, 300});
  context.layout();
  auto previous = below.bounds();
  click(context, {16, 8});
  CHECK(glyphRuns(context) < 30);
  auto y = bar.bounds().height + 5;
  REQUIRE(context.dispatchEvent(Input{Action::Wheel, {16, y}, 0, false, {}, {0, 1000000}}));
  CHECK(glyphRuns(context) < 30);
  // Last row is aligned with the viewport bottom; hover the preceding submenu.
  auto h = text::TextLayoutEngine{}.layout("More", bar.style().font).size.height + 10;
  auto submenuY = 300.f - h - h / 2;
  REQUIRE(context.dispatchEvent(Input{Action::Move, {16, submenuY}}));
  CHECK(glyphRuns(context) < 35);
  // Submenu is anchored to the parent row, flips if necessary, and retains callbacks.
  CHECK(context.dispatchEvent(Input{Action::Move, {180, submenuY}}));
  click(context, {180, submenuY});
  CHECK(nested == 1);
  click(context, {16, 8});
  REQUIRE(context.dispatchEvent(Input{Action::Wheel, {16, y}, 0, false, {}, {0, 1000000}}));
  click(context, {16, 295});
  CHECK(invoked == 1);
  CHECK(last.checked());
  CHECK(below.bounds().y == previous.y);
}
