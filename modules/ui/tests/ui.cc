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

TEST_CASE("Parents create typed elements and preserve the existing tree on a second root") {
  ui::Context tree;
  tree.resize({400, 200});
  auto& root = tree.createElement<ui::Panel>();
  auto& row = root.createElement<ui::Panel>(ui::Orientation::Horizontal, 8);
  auto& button = row.createElement<ui::Button>("Save");
  REQUIRE(root.parent() == nullptr);
  REQUIRE(row.parent() == &root);
  REQUIRE(button.parent() == &row);
  REQUIRE_THROWS_AS(tree.createElement<ui::Label>("Replacement"), std::logic_error);
  tree.layout();
  CHECK_FALSE(tree.needsLayout());
  auto& label = row.createElement<ui::Label>("Ready");
  CHECK(tree.needsLayout());
  tree.layout();
  CHECK(label.bounds().x == button.bounds().width + 8);

  auto detached = root.remove(row);
  REQUIRE(detached.get() == &row);
  CHECK(row.parent() == nullptr);
  CHECK(button.parent() == &row);
  tree.setRoot(nullptr);
  auto& toolbar = tree.createElement<ui::Toolbar>();
  toolbar.add(std::move(detached));
  CHECK(row.parent() == &toolbar);
  tree.layout();
  CHECK(button.bounds().width > 0);
}

TEST_CASE("Shared element text, CSS precedence and typed input work across the tree") {
  using namespace ui;
  Context tree;
  tree.resize({400, 300});
  auto& root = tree.createElement<Panel>();
  root.setText("Heading");
  auto& label = root.createElement<Label>("Ready");
  auto& button = root.createElement<Button>("Save");
  auto& bar = root.createElement<MenuBar>();
  auto& generic = root.createElement<Element>();
  generic.setText("Plain element");
  tree.setStyleSheet(
    "label { color: #abc; font-weight: bold; } * { color: #111; padding: 2px 4px; }");
  CHECK(label.style().foreground.red == 170);
  CHECK(label.style().font.bold);
  CHECK(button.style().foreground.red == 17);
  CHECK(button.style().radius == 5);
  CHECK(bar.style().padding.left == 8);
  CHECK_THROWS_AS(bar.setCss("padding:0"), std::invalid_argument);
  label.setCss("color:#10203040; width:140px; height:40px; margin:1px 2px 3px 4px; font-size:16px");
  CHECK(label.style().foreground.alpha == 64);
  CHECK(label.style().font.size == 16);
  CHECK_THROWS_AS(label.setCss("color:white; padding:-1px"), std::invalid_argument);
  CHECK_THROWS_AS(tree.setStyleSheet("bogus { color:white }"), std::invalid_argument);
  CHECK(label.style().foreground.alpha == 64);
  CHECK(button.style().foreground.red == 17);
  graphics::DisplayList list;
  graphics::Canvas canvas(list);
  tree.paint(canvas);
  CHECK(label.bounds().y > 3);
  CHECK(label.bounds().x == 8);
  CHECK(label.bounds().width == 140);
  CHECK(label.bounds().height == 40);
  CHECK(generic.desired().height > 4);
  std::vector<std::string> seen;
  auto child = label.events.subscribe<Input>([&](const Input& e) {
    if (e.action == Action::Down) {
      seen.push_back("child");
    }
  });
  auto parent = root.events.subscribe<Input>([&](const Input& e) {
    if (e.action == Action::Down) {
      seen.push_back("parent");
    }
  });
  tree.dispatchEvent(Input{Action::Down, {10, label.bounds().y + 1}});
  CHECK(seen == std::vector<std::string>{"child", "parent"});
  label.setCss("");
  CHECK(label.style().foreground.red == 170);
}

TEST_CASE("Wheel scrolling moves hit targets and clamps offsets after resize") {
  using namespace ui;
  Context tree;
  tree.resize({120, 50});
  auto& root = tree.createElement<Panel>();
  root.setCss("overflow:auto");
  auto& first = root.createElement<Button>("First");
  auto& second = root.createElement<Button>("Second");
  first.setCss("height:50px");
  second.setCss("height:50px");
  int clicks = 0;
  auto connection = second.clicked.subscribe<Clicked>([&](auto&) {
    ++clicks;
  });
  Input wheel{Action::Wheel, {12, 12}, 0, false, {}, {0, 70}};
  REQUIRE(tree.dispatchEvent(wheel));
  CHECK(root.scrollOffset().y == 50);
  CHECK_FALSE(tree.dispatchEvent(wheel));
  CHECK(second.bounds().y == 0);
  tree.dispatchEvent(Input{Action::Down, {12, 12}});
  tree.dispatchEvent(Input{Action::Up, {12, 12}});
  CHECK(clicks == 1);
  tree.resize({300, 300});
  tree.layout();
  CHECK(root.scrollOffset().y == 0);
  tree.setRoot(nullptr);
  auto& line = tree.createElement<Label>("A deliberately long line");
  line.setScrollable(true);
  tree.resize({30, 50});
  tree.layout();
  REQUIRE(line.scrollTo({500, 0}));
  CHECK(line.scrollOffset().x == line.scrollLimit().x);
}

TEST_CASE("Overlays block click through and defer destruction while a listener runs") {
  using namespace ui;
  Context tree;
  tree.resize({320, 200});
  auto& root = tree.createElement<Panel>();
  auto& command = root.createElement<MenuBar>().addMenu("File").addItem("Open");
  command.setShortcut(Shortcut{'o'});
  auto& behind = root.createElement<Button>("Behind");
  behind.setBox({.expand = true});
  int count = 0;
  auto action = command.invoked.subscribe<MenuInvoked>([&](auto&) {
    ++count;
  });
  auto click = behind.clicked.subscribe<Clicked>([&](auto&) {
    ++count;
  });
  auto outside = [&] {
    tree.dispatchEvent(Input{Action::Down, {10, 100}});
    tree.dispatchEvent(Input{Action::Up, {10, 100}});
  };
  tree.openOverlay(OverlayKind::Popup, {100, 40, 120, 80});
  outside();
  CHECK_FALSE(tree.overlay());
  CHECK(count == 0);
  auto& modal = tree.openOverlay(OverlayKind::Modal, {100, 40, 120, 80});
  auto& close = modal.createElement<Button>("Close");
  auto dismiss = close.clicked.subscribe<Clicked>([&](auto&) {
    tree.closeOverlay();
    CHECK(tree.overlay() == &modal);
  });
  outside();
  REQUIRE(tree.overlay());
  CHECK(tree.dispatchEvent(Input{Action::KeyDown, {}, 'o'}));
  CHECK(count == 0);
  tree.dispatchEvent(Input{Action::Down, {110, 50}});
  tree.dispatchEvent(Input{Action::Up, {110, 50}});
  CHECK_FALSE(tree.overlay());
  CHECK(tree.dispatchEvent(Input{Action::KeyDown, {}, 'o'}));
  CHECK(count == 1);
  outside();
  CHECK(count == 2);
  tree.openOverlay(OverlayKind::Modal, {300, 180, 120, 80});
  graphics::DisplayList list;
  graphics::Canvas canvas(list);
  tree.paint(canvas);
  CHECK(tree.overlay()->bounds().x == 200);
  CHECK(tree.dispatchEvent(Input{Action::KeyDown, {}, 27}));
  CHECK_FALSE(tree.overlay());
  CHECK_THROWS_AS(tree.openOverlay(OverlayKind::Popup, {0, 0, 0, 0}), std::invalid_argument);
}

TEST_CASE("Panel gap overrides constructor spacing until removed") {
  ui::Context context;
  auto& panel = context.createElement<ui::Panel>(ui::Orientation::Vertical, 3);
  auto& first = panel.createElement<ui::Label>("First");
  auto& next = panel.createElement<ui::Label>("Next");
  context.resize({200, 200});
  auto gap = [&] {
    context.layout();
    return next.bounds().y - first.bounds().y - first.bounds().height;
  };
  CHECK(gap() == 3);
  panel.setCss("gap: 8px");
  CHECK(gap() == 8);
  panel.setCss("gap: 0");
  CHECK(gap() == 0);
  panel.setCss("");
  CHECK(gap() == 3);
  CHECK_THROWS_AS(panel.setCss("gap: -1px"), std::invalid_argument);
}

TEST_CASE("Image fits a pixel crop using resource density and content alignment") {
  ui::Image image;
  CHECK(image.intrinsicSize() == ui::Size{});
  image.setSource(std::make_shared<const graphics::ImageData>(
    core::Size<int>{12, 4}, std::vector<std::uint32_t>(48), 2));
  image.setSourceRect(core::Rect<int>{4, 0, 8, 4});
  CHECK(image.intrinsicSize() == ui::Size{4, 2});
  image.arrange({1, 2, 20, 20});
  graphics::DisplayList list;
  graphics::Canvas canvas(list);
  auto destination = [&](ui::ImageFit fit) {
    list.clear();
    image.setFit(fit);
    image.paint(canvas);
    REQUIRE(list.commands().size() == 4);
    return std::get<graphics::DrawImage>(list.commands()[2]).destination;
  };
  CHECK(destination(ui::ImageFit::Natural).x == 9);
  CHECK(destination(ui::ImageFit::Contain).y == 7);
  CHECK(destination(ui::ImageFit::Stretch).height == 20);
  CHECK(destination(ui::ImageFit::Cover).x == -9);
  image.setSourceRect(core::Rect<int>{5, 0, 8, 4});
  CHECK(image.intrinsicSize() == ui::Size{});
}

TEST_CASE("Editor navigates graphemes and preserves selections across undo and IME") {
  text::Editor editor;
  std::string first = "e\xcc\x81";
  std::string emoji = "👩‍💻";
  editor.reset(first + emoji);
  CHECK(editor.adjacent(false) == first.size());
  editor.select(1, first.size());
  CHECK(editor.selected() == first);
  editor.compose("文");
  CHECK(editor.value() == first + emoji);
  CHECK_FALSE(editor.replace("ab", 2));
  CHECK_FALSE(editor.replace("x", 2, [](auto) { return false; }));
  CHECK(editor.replace(editor.preedit(), 2));
  CHECK(editor.preedit().empty());
  CHECK(editor.value() == "文" + emoji);
  REQUIRE(editor.undo());
  CHECK(editor.selected() == first);
  REQUIRE(editor.redo());
  CHECK(editor.caret() == std::string("文").size());
  CHECK_THROWS_AS(editor.replace("\xff"), std::invalid_argument);
  editor.reset("one two");
  CHECK(editor.adjacent(false, true) == 4);
  editor.select(0, 0);
  CHECK(editor.adjacent(true, true) == 3);
  CHECK_FALSE(editor.undo());
}

TEST_CASE("Text position queries use retained visual lines and RTL origin") {
  auto layout = text::TextLayoutEngine{}.layout("سلام", {}, 320);
  auto start = layout.cursor(0);
  CHECK(start.x > 0);
  CHECK(layout.hitTest({start.x, 1}) == 0);
  CHECK(layout.visual(0, false) > 0);
  CHECK_THROWS_AS(layout.cursor(1), std::invalid_argument);
  auto lines = text::TextLayoutEngine{}.layout("first\nsecond");
  CHECK(lines.cursor(6).y > 0);
  CHECK(lines.hitTest({0, lines.cursor(6).y + 1}) == 6);
  CHECK(lines.selection(9, 2).size() >= 2);
  CHECK(lines.selection(2, 2).empty());
}
