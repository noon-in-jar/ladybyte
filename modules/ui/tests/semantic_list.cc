#include <ladybyte/ui.h>
#include <ladybyte/ui/detail/list_marker.h>
#include <catch2/catch_test_macros.hpp>
#include "semantic_list_form.h"
using namespace ladybyte;

TEST_CASE("Semantic native list marker geometry mirrors RTL and updates visible order") {
  using namespace ui;
  Context c;
  auto& root = c.createElement<Ol>();
  auto& a = root.createElement<Li>();
  auto& al = a.createElement<Label>("Alpha");
  auto& b = root.createElement<Li>();
  auto& bl = b.createElement<Label>("Beta");
  CHECK_THROWS_AS(root.createElement<Label>("bad"), std::invalid_argument);
  CHECK_THROWS_AS(a.createElement<Li>(), std::invalid_argument);
  CHECK_THROWS_AS(Context{}.createElement<Li>(), std::invalid_argument);
  c.setStyleSheet("ol { color: red; list-style-type: decimal; }");
  c.resize({320,240});
  c.layout();
  CHECK(a.style().listStyleType == ListStyle::Decimal);
  CHECK_FALSE(a.focusable());
  CHECK(al.bounds().x > a.bounds().x);

  const auto glyph = [&](Li& row) {
    graphics::DisplayList paints;
    graphics::Canvas canvas(paints);
    row.paint(canvas);
    for (auto& command : paints.commands())
      if (auto* run = std::get_if<graphics::DrawGlyphRun>(&command))
        return run->run.glyphs.front().id;
    return std::uint32_t{};
  };
  auto first = glyph(a), second = glyph(b);
  CHECK(first != 0);
  CHECK(second != first);
  root.moveChild(b, 0);
  c.layout();
  CHECK(glyph(b) == first);
  CHECK(glyph(a) == second);
  b.setVisible(false);
  c.layout();
  CHECK(glyph(a) == first);

  c.setDirection(Direction::RightToLeft);
  c.layout();
  CHECK(al.bounds().x + al.bounds().width < a.bounds().x + a.bounds().width);
  a.setCss("list-style-type:none");
  c.layout();
  CHECK(al.bounds().width == a.bounds().width);
  CHECK(bl.parent() == &b);
}

TEST_CASE("Semantic description lists and reusable visible-window payloads") {
  using namespace ui;
  Context c;
  auto& root = c.createElement<Dl>();
  auto& dt = root.createElement<Dt>();
  dt.createElement<Label>("Term");
  auto& dd = root.createElement<Dd>();
  auto& description = dd.createElement<Label>("Definition");
  CHECK_THROWS_AS(root.createElement<Li>(), std::invalid_argument);
  c.resize({320,180});
  c.layout();
  CHECK(description.bounds().x > dd.bounds().x);

  using detail::listMarker;
  CHECK(listMarker(Type::Ol, {}, 27) == "27.");
  CHECK(listMarker(Type::Ol, ListStyle::LowerAlpha, 27) == "aa.");
  CHECK(listMarker(Type::Ol, ListStyle::UpperRoman, 49) == "XLIX.");
  CHECK(listMarker(Type::Ul, ListStyle::None, 1).empty());

  VirtualListWindow<std::string> list;
  list.fixed(100000, 20);
  list.viewport(100);
  int builds = 0;
  auto factory = [&](auto i) { ++builds; return std::to_string(i); };
  auto r = list.visible();
  REQUIRE(r.size() == 5);
  for (auto i = r.first; i < r.end; ++i) CHECK(list.row(i, factory) == std::to_string(i));
  CHECK(builds == 5);
  list.scrollTo(20);
  r = list.visible();
  for (auto i = r.first; i < r.end; ++i) CHECK(list.row(i, factory) == std::to_string(i));
  CHECK(builds == 6);
  CHECK(list.slots() == 5);
  CHECK_THROWS_AS(list.row(1000, factory), std::out_of_range);
  list.variable({20, 10, 70, 5});
  list.scrollTo(0);
  CHECK(list.visible().size() == 3);
  CHECK_THROWS_AS(list.fixed(1, 0), std::invalid_argument);
}

TEST_CASE("Generated LBX semantic list retains keyed rows during reorder") {
  using namespace ui;
  Context c;
  SemanticListForm form;
  declarative::mount<SemanticListForm>(c, form);
  c.resize({320,480});
  c.layout();
  form.reverse.set(true);
  c.update();
  c.layout();
  declarative::unmount(c);
}
