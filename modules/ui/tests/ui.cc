#include <ladybyte/ui.h>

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
