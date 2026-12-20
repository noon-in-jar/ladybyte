#include <ladybyte/ui.h>
#include <ladybyte/ui/menu/menu_bar.h>

#include <catch2/catch_test_macros.hpp>
using namespace ladybyte;

TEST_CASE("Layout preserves visual runs, clusters and UTF-8 line breaking") {
  text::TextLayoutEngine engine;
  auto layout = engine.layout("ABC سلام");
  CHECK(layout.size.width > 0);
  CHECK(layout.size.height > 0);
  bool rtl = false;
  for (auto& run : layout.runs) {
    REQUIRE(run.font);
    if (run.rightToLeft) {
      rtl = true;
      REQUIRE(run.glyphs.size() > 1);
      CHECK(run.glyphs.front().cluster > run.glyphs.back().cluster);
      for (auto& g : run.glyphs) {
        CHECK(g.cluster >= 4);
      }
    }
  }
  CHECK(rtl);
  auto constrained = engine.layout("سلام", {}, 400);
  REQUIRE_FALSE(constrained.runs.empty());
  CHECK(constrained.runs.front().origin.x == 0);
  CHECK(engine.layout("one two three four", {}, 30).size.height > layout.size.height);
  CHECK_THROWS_AS(engine.layout("\xff"), std::invalid_argument);
}

TEST_CASE("Box layout respects axes, margins, padding and remaining space") {
  ui::Context ctx;
  auto root = std::make_unique<ui::Panel>(ui::Orientation::Vertical, 5);
  root->setPadding({5, 5, 5, 5});
  auto bar = std::make_unique<ui::Toolbar>();
  auto& a = bar->add(std::make_unique<ui::Button>("File"));
  auto& b = bar->add(std::make_unique<ui::Button>("Edit"));
  auto& top = root->add(std::move(bar));
  auto& body = root->add(std::make_unique<ui::Panel>());
  body.setBox({.limits = {{50, 10}, {50, 200}},
    .margin = {0, 2, 0, 3},
    .expand = true,
    .align = ui::Align::Center});
  ctx.setRoot(std::move(root));
  ctx.resize({300, 200});
  ctx.layout();
  CHECK(top.bounds().width == 290);
  CHECK(b.bounds().x == a.bounds().x + a.bounds().width + 6);
  CHECK(body.bounds().x == 125);
  CHECK(body.bounds().y == top.bounds().height + 12);
  CHECK(body.bounds().y + body.bounds().height == 192);
  ctx.resize({400, 200});
  CHECK(ctx.needsLayout());
  ctx.layout();
  CHECK(body.bounds().x == 175);
}

TEST_CASE("Pointer capture, click, keyboard focus and removal") {
  ui::Context ctx;
  auto panel = std::make_unique<ui::Panel>();
  auto* parent = panel.get();
  auto button = std::make_unique<ui::Button>("OK");
  int clicks = 0;
  auto connection = button->clicked.subscribe<ui::Clicked>([&](auto&) {
    ++clicks;
  });
  auto& target = panel->add(std::move(button));
  ctx.setRoot(std::move(panel));
  ctx.resize({200, 100});
  graphics::DisplayList list;
  graphics::Canvas c(list);
  ctx.paint(c);
  CHECK_FALSE(ctx.needsRedraw());
  auto send = [&](ui::Action action, float y = 10) {
    return ctx.dispatchEvent(ui::Input{action, {10, y}, 32});
  };
  using enum ui::Action;
  CHECK(send(Move));
  CHECK(target.state().hovered);
  CHECK(ctx.needsRedraw());
  CHECK_FALSE(ctx.needsLayout());
  CHECK(send(Down));
  CHECK(target.state().focused);
  CHECK(send(Move, 99));
  CHECK(target.state().pressed);
  CHECK_FALSE(target.state().hovered);
  CHECK(send(Up, 99));
  CHECK(clicks == 0);
  CHECK(send(Down));
  CHECK(send(Up));
  CHECK(clicks == 1);
  CHECK(send(KeyDown));
  CHECK(clicks == 2);
  target.setEnabled(false);
  CHECK_FALSE(send(Down));
  CHECK_FALSE(send(KeyDown));
  target.setEnabled(true);
  CHECK(send(Down));
  auto removed = parent->remove(target);
  REQUIRE(removed);
  CHECK_FALSE(removed->parent());
  CHECK_FALSE(removed->state().pressed);
  CHECK_FALSE(send(Up));
  CHECK_FALSE(send(KeyDown));
  CHECK(clicks == 2);
}

TEST_CASE("Rejecting a cycle leaves the owning pointer intact") {
  auto root = std::make_unique<ui::Panel>();
  auto child = std::make_unique<ui::Panel>();
  auto* nested = child.get();
  root->add(std::move(child));
  CHECK_THROWS_AS(nested->add(std::move(root)), std::invalid_argument);
  REQUIRE(root);
  CHECK(nested->parent() == root.get());
}

TEST_CASE("Popup clicks and shortcuts publish the same post-toggle menu event") {
  using namespace ui;
  Context tree;
  auto root = std::make_unique<Panel>();
  auto bar = std::make_unique<MenuBar>();
  auto& view = bar->addMenu("View");
  auto& grid = view.addItem("Grid", MenuItemType::Checkable);
  grid.setShortcut(Shortcut{'g', {.ctrl = true}});
  std::vector<bool> states;
  auto connection = grid.invoked.subscribe<MenuInvoked>([&](const MenuInvoked& event) {
    CHECK(&event.item == &grid);
    states.push_back(event.item.checked());
  });
  auto& top = root->add(std::move(bar));
  auto& body = root->add(std::make_unique<Button>("Behind"));
  body.setBox({.expand = true});
  tree.resize({480, 300});
  tree.setRoot(std::move(root));
  tree.layout();
  auto click = [&](float y) {
    CHECK(tree.dispatchEvent(Input{Action::Down, {16, y}}));
    CHECK(tree.dispatchEvent(Input{Action::Up, {16, y}}));
  };
  float row = top.bounds().height + 8;
  click(8);
  graphics::DisplayList list;
  graphics::Canvas canvas(list);
  tree.paint(canvas);
  click(row);
  CHECK(states == std::vector<bool>{true});
  CHECK(tree.needsRedraw());
  click(row);
  REQUIRE(body.state().focused);
  CHECK_FALSE(tree.dispatchEvent(Input{Action::KeyDown, {}, 'g'}));
  CHECK_FALSE(
    tree.dispatchEvent(Input{Action::KeyDown, {}, 'g', false, {.ctrl = true, .shift = true}}));
  Input key{Action::KeyDown, {}, 'g', false, {.ctrl = true}};
  REQUIRE(tree.dispatchEvent(key));
  CHECK(tree.dispatchEvent(Input{Action::KeyDown, {}, 'g', true, {.ctrl = true}}));
  CHECK(states == std::vector<bool>{true, false});
  click(8);
  REQUIRE(tree.dispatchEvent(Input{Action::KeyDown, {}, 27}));
  click(row);
  CHECK(body.state().focused);
  grid.setEnabled(false);
  CHECK_FALSE(tree.dispatchEvent(key));
  click(8);
  click(row);
  CHECK(states.size() == 2);
}

TEST_CASE("Nested menus respect disabled ancestors, cancellation and radio groups") {
  using namespace ui;
  Context tree;
  auto root = std::make_unique<Panel>();
  auto bar = std::make_unique<MenuBar>();
  auto& file = bar->addMenu("File");
  auto& mode = file.addSubmenu("Mode");
  file.addSeparator();
  auto& a = mode.addItem("A", MenuItemType::Radio);
  auto& b = mode.addItem("B", MenuItemType::Radio);
  b.setShortcut(Shortcut{'b'});
  CHECK_THROWS_AS(mode.entry()->setShortcut(Shortcut{'m'}), std::invalid_argument);
  CHECK_THROWS_AS(file.addItem("Open").setChecked(true), std::logic_error);
  auto& top = root->add(std::move(bar));
  auto* panel = root.get();
  tree.resize({500, 300});
  tree.setRoot(std::move(root));
  Input key{Action::KeyDown, {}, 'b'};
  CHECK(tree.dispatchEvent(key));
  CHECK(b.checked());
  float y = top.bounds().height + 8;
  for (auto action : {Action::Down, Action::Up}) {
    tree.dispatchEvent(Input{action, {16, 8}});
  }
  REQUIRE(tree.dispatchEvent(Input{Action::Move, {16, y}}));
  for (auto action : {Action::Down, Action::Up}) {
    tree.dispatchEvent(Input{action, {170, y}});
  }
  CHECK(a.checked());
  CHECK_FALSE(b.checked());
  mode.entry()->setEnabled(false);
  CHECK_FALSE(tree.dispatchEvent(key));
  mode.entry()->setEnabled(true);
  panel->setVisible(false);
  CHECK_FALSE(tree.dispatchEvent(key));
  panel->setVisible(true);
  panel->setEnabled(false);
  CHECK_FALSE(tree.dispatchEvent(key));
  panel->setEnabled(true);
  tree.dispatchEvent(Input{Action::Down, {16, 8}});
  tree.dispatchEvent(Input{Action::Cancel});
  CHECK_FALSE(tree.dispatchEvent(Input{Action::Down, {16, y}}));
  auto detached = panel->remove(top);
  CHECK_FALSE(tree.dispatchEvent(key));
}

TEST_CASE("A root menu bar leaves space below its titles for commands") {
  using namespace ui;
  Context tree;
  auto bar = std::make_unique<MenuBar>();
  auto& open = bar->addMenu("File").addItem("Open");
  int calls = 0;
  auto connection = open.invoked.subscribe<MenuInvoked>([&](const auto&) {
    ++calls;
  });
  auto* top = bar.get();
  tree.resize({400, 300});
  tree.setRoot(std::move(bar));
  tree.layout();
  REQUIRE(top->bounds().height < 100);
  for (float y : {8.f, top->bounds().height + 8}) {
    tree.dispatchEvent(Input{Action::Down, {16, y}});
    tree.dispatchEvent(Input{Action::Up, {16, y}});
  }
  CHECK(calls == 1);
}
