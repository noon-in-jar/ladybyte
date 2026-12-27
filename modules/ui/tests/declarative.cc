#include <ladybyte/ui/declarative.h>

#include <catch2/catch_test_macros.hpp>

using namespace ladybyte;
using namespace ui::declarative;

namespace {
  struct Probe : ui::Element {
      static inline int live{};

      Probe() {
        ++live;
      }

      ~Probe() override {
        --live;
      }
  };
}  // namespace

TEST_CASE("Declarative descriptions defer construction and retain native ownership") {
  ui::Context context;
  auto content = Panel(Element<Probe>());
  CHECK(Probe::live == 0);
  setContent(context, std::move(content));
  CHECK(Probe::live == 1);
  unmount(context);
  CHECK(Probe::live == 0);
  auto& root = context.createElement<ui::Panel>();
  root.createElement<Probe>();
  CHECK(Probe::live == 1);
  CHECK_THROWS_AS(setContent(context, Panel()), std::logic_error);
}

namespace {
  struct TestMeter : ui::Element {
      static inline TestMeter* instance;
      int writes{}, value{};

      TestMeter() {
        instance = this;
      }

      void setValue(int v) {
        value = v;
        ++writes;
      }
  };
}  // namespace

TEST_CASE("Changed setters, CSS precedence and removal restore defaults") {
  ui::Context context;
  context.setStyleSheet(".active {padding: 4px} #meter {padding: 8px}");
  auto make = [] {
    return Element<TestMeter>().property<&TestMeter::setValue>(3, 0).id("meter").addClass("active");
  };
  setContent(context, make());
  auto* meter = TestMeter::instance;
  CHECK(meter->style().padding.left == 8);
  context.layout();
  setContent(context, make());
  CHECK_FALSE(context.needsLayout());
  CHECK(meter->writes == 1);
  setContent(context, Element<TestMeter>().addClass("active"));
  CHECK(TestMeter::instance == meter);
  CHECK(meter->value == 0);
  CHECK(meter->writes == 2);
  CHECK(meter->style().padding.left == 4);
}

TEST_CASE("Handlers replace, disconnect and defer removal during publication") {
  ui::Context context;
  int calls = 0;
  setContent(context, Element<TestMeter>().on<ui::Input>([&](auto&) {
    ++calls;
  }));
  setContent(context, Element<TestMeter>().on<ui::Input>([&](auto&) {
    calls += 2;
  }));
  TestMeter::instance->events.publish(ui::Input(ui::Action::Move));
  CHECK(calls == 2);
  setContent(context, Element<TestMeter>());
  TestMeter::instance->events.publish(ui::Input(ui::Action::Move));
  CHECK(calls == 2);
  setContent(context, Element<TestMeter>().on<ui::Input>([&](auto&) {
    setContent(context, Element<Probe>());
    context.update();
    CHECK(Probe::live == 0);
  }));
  TestMeter::instance->events.publish(ui::Input(ui::Action::Move));
  context.update();
  CHECK(Probe::live == 1);
}

TEST_CASE("Keys move native widgets without detaching focused input") {
  ui::Context context;
  context.resize({240, 120});
  setContent(context,
    Toolbar(Element<TestMeter>().css("width:40px;height:40px").key("m"), Element<Probe>().key("p")));
  auto* meter = TestMeter::instance;
  context.layout();
  auto pos = meter->bounds();
  context.dispatchEvent(ui::Input(ui::Action::Down, {pos.x + 1, pos.y + 1}));
  REQUIRE(meter->state().focused);
  setContent(context, Toolbar(Button("new").key("n"), Element<TestMeter>().key("m")));
  context.layout();
  REQUIRE(meter == TestMeter::instance);
  CHECK(meter->state().focused);
  CHECK(meter->bounds().x > pos.x);
  CHECK(Probe::live == 0);
  setContent(context, Toolbar(Element<TestMeter>().key("m"), Button("new").key("n")));
  context.layout();
  CHECK(meter->bounds().x == pos.x);
  CHECK(meter->state().focused);
  CHECK_THROWS_AS(Panel(Label().key(1), Label().key("1")), std::invalid_argument);
  setContent(context, Toolbar(Element<Probe>().key("m")));
  CHECK(Probe::live == 1);
}

namespace {
  struct Counter {
      State<int> count;
      int* renders;

      auto render() {
        ++*renders;
        return Element<TestMeter>().property<&TestMeter::setValue>(count.get(), 0);
      }
  };
}  // namespace

TEST_CASE("Only dependent components render once per update") {
  ui::Context context;
  State<int> first(0), second(0);
  int a = 0, b = 0;
  setContent(context, Panel(Component<Counter>(first, &a), Component<Counter>(second, &b)));
  first.set(1);
  first.set(2);
  CHECK(a == 1);
  context.update();
  CHECK(a == 2);
  CHECK(b == 1);
  first.set(2);
  context.update();
  CHECK(a == 2);
  unmount(context);
  first.set(4);
  context.update();
  CHECK(a == 2);
  mount<Counter>(context, first, &a);
  CHECK(TestMeter::instance->value == 4);
}

TEST_CASE("Conditional and collection children flatten in order") {
  ui::Context context;
  auto list = [](bool show, std::vector<int> ids) {
    return Panel(If(show,
                   [] {
                     return Toolbar(Element<Probe>());
                   }),
      ForEach(ids, [](int id) {
        return Element<Probe>().key(id);
      }));
  };
  setContent(context, list(true, {1, 2}));
  CHECK(Probe::live == 3);
  setContent(context, list(false, {2, 3}));
  CHECK(Probe::live == 2);
  setContent(context, list(false, {}));
  CHECK(Probe::live == 0);
}

TEST_CASE("Typed references follow attachment and imperative edits survive equal declarations") {
  ElementRef<ui::Label> ref;
  {
    ui::Context context;
    setContent(context, Panel(Label("a").ref(ref)));
    auto* label = ref.get();
    REQUIRE(label);
    label->setText("edited");
    setContent(context, Panel(Label("a").ref(ref)));
    CHECK(ref.get() == label);
    CHECK(label->text() == "edited");
    setContent(context, Panel(Label("b").ref(ref)));
    CHECK(label->text() == "b");
    setContent(context, Panel(Label("b")));
    CHECK_FALSE(ref.get());
    setContent(context, Panel(Label("c").ref(ref)));
    setContent(context, Panel());
    CHECK_FALSE(ref.get());
    setContent(context, Label().ref(ref));
    REQUIRE(ref.get());
  }
  CHECK_FALSE(ref.get());
}

TEST_CASE("A native click can request its own replacement") {
  ui::Context context;
  ElementRef<ui::Button> ref;
  setContent(context, Button("go").ref(ref).on<ui::Clicked>([&](const auto&) {
    setContent(context, Label("done"));
    CHECK(ref.get());
  }));
  context.resize({100, 50});
  context.dispatchEvent(ui::Input(ui::Action::Down, {5, 5}));
  context.dispatchEvent(ui::Input(ui::Action::Up, {5, 5}));
  CHECK(ref.get());
  context.update();
  CHECK_FALSE(ref.get());
}

TEST_CASE("Direct text binding skips render and unchanged formatted values") {
  struct Hud {
      State<int> hp;
      ElementRef<ui::Label> ref;
      int* renders;

      auto render() {
        ++*renders;
        return Label().ref(ref).bindText(hp, [](int value) {
          return std::to_string(value / 10);
        });
      }
  };

  ui::Context context;
  State<int> hp(10);
  ElementRef<ui::Label> label;
  int renders = 0;
  mount<Hud>(context, hp, label, &renders);
  REQUIRE(label.get());
  CHECK(label.get()->text() == "1");
  context.layout();
  hp.set(11);
  context.update();
  CHECK_FALSE(context.needsLayout());
  hp.set(30);
  context.update();
  CHECK(label.get()->text() == "3");
  CHECK(renders == 1);
  setContent(context,
    Label()
      .bindText(hp,
        [](int x) {
          return std::to_string(x);
        })
      .ref(label));
  setContent(context, Label().ref(label));
  hp.set(50);
  context.update();
  CHECK(label.get()->text().empty());
}

TEST_CASE("Menu commands keep native state and receive the latest callback") {
  ui::Context context;
  ElementRef<ui::MenuBar> bar;
  int calls = 0;
  auto menu = [&](int n) {
    return MenuBar(Menu("View",
                     MenuItem("Grid", ui::MenuItemType::Checkable).onInvoked([&, n](auto&) {
                       calls += n;
                     }),
                     Separator(),
                     MenuItem("Reset")))
      .ref(bar);
  };
  setContent(context, menu(1));
  auto& grid = bar.get()->menuAt(0).itemAt(0);
  grid.setChecked(true);
  setContent(context, menu(3));
  auto& current = bar.get()->menuAt(0).itemAt(0);
  CHECK(current.checked());
  current.invoked.publish(ui::MenuInvoked(current));
  CHECK(calls == 3);
  setContent(context, MenuBar(Menu("File", MenuItem("New"))).ref(bar));
  CHECK(bar.get()->menuAt(0).itemAt(0).label() == "New");
}

TEST_CASE("Managed ownership rejects external detach and releases references on failure") {
  ui::Context context;
  ElementRef<ui::Panel> panel;
  ElementRef<ui::Label> label;
  setContent(context, Panel(Label().ref(label)).ref(panel));
  CHECK_THROWS_AS(panel.get()->remove(*label.get()), std::logic_error);
  CHECK_THROWS_AS(setContent(context, Panel(Label().css("padding: -5px"))), std::invalid_argument);
  CHECK_FALSE(label.get());
  CHECK_FALSE(panel.get());
  setContent(context, Label().ref(label));
  REQUIRE(label.get());
  context.setRoot(nullptr);
  CHECK_FALSE(label.get());
}

TEST_CASE("Conditional state subscriptions expire and keyed components retain instances") {
  struct Choice {
      State<bool> active;
      State<int> source;
      int* renders;

      auto render() {
        ++*renders;
        return Label(active.get() ? std::to_string(source.get()) : "off");
      }
  };

  ui::Context context;
  State<bool> active(true);
  State<int> source(1);
  int renders = 0;
  auto choice = [&] {
    return Component<Choice>(active, source, &renders).key("choice");
  };
  setContent(context, Panel(choice(), Label().key("other")));
  setContent(context, Panel(Label().key("other"), choice()));
  CHECK(renders == 1);
  active.set(false);
  context.update();
  source.set(2);
  context.update();
  CHECK(renders == 2);
  active.set(true);
  context.update();
  CHECK(renders == 3);
}

TEST_CASE("Positional children retain only compatible types at the same index") {
  ui::Context context;
  ElementRef<ui::Label> label;
  setContent(context, Panel(Label("a").ref(label), Label("b")));
  auto* old = label.get();
  setContent(context, Panel(Label("b").ref(label), Label("a")));
  CHECK(label.get() == old);
  CHECK(label.get()->text() == "b");
  setContent(context, Panel(Button("b"), Label("a")));
  CHECK_FALSE(label.get());
}

TEST_CASE("Nested components batch local click writes and disconnect before destruction") {
  struct Local {
      ElementRef<ui::Button> ref;
      int* destroyed;
      State<int> count{0};

      ~Local() {
        ++*destroyed;
      }

      auto render() {
        return Button(std::to_string(count.get())).ref(ref).on<ui::Clicked>([this](auto&) {
          count.set(count.get() + 1);
          count.set(count.get() + 1);
        });
      }
  };

  ElementRef<ui::Button> ref;
  int destroyed = 0;
  ui::Context context;
  auto child = [&] {
    return Component<Local>(ref, &destroyed).key("counter");
  };
  setContent(context, Panel(child()));
  REQUIRE(ref.get());
  auto* button = ref.get();
  button->clicked.publish(ui::Clicked{});
  CHECK(button->text() == "0");
  setContent(context, Panel(Label("first"), child()));
  REQUIRE(ref.get() == button);
  CHECK(button->text() == "2");
  button->clicked.publish(ui::Clicked{});
  context.update();
  CHECK(button->text() == "4");
  CHECK(destroyed == 0);
  unmount(context);
  CHECK_FALSE(ref.get());
  CHECK(destroyed == 1);
}

TEST_CASE("Nested dispatch defers pending content through exceptional delivery") {
  ui::Context context;
  core::EventDispatcher outer, inner;
  auto first = inner.subscribe<ui::Clicked>([&](auto&) {
    setContent(context, Element<Probe>());
    context.update();
    CHECK(Probe::live == 0);
  });
  auto second = outer.subscribe<ui::Clicked>([&](auto&) {
    inner.publish(ui::Clicked{});
    context.update();
    CHECK(Probe::live == 0);
    throw std::runtime_error("interrupted");
  });
  REQUIRE_THROWS_AS(outer.publish(ui::Clicked{}), std::runtime_error);
  context.update();
  CHECK(Probe::live == 1);
}

TEST_CASE("Declarative removal delivers focus loss while references are live") {
  ui::Context context;
  ElementRef<ui::Button> ref;
  int losses = 0;
  setContent(context,
    Panel(Button("child").ref(ref).autoFocus(true).on<ui::FocusLost>([&](const auto& e) {
      CHECK(e.previous == ref.get());
      ++losses;
    })));
  REQUIRE(ref.get()->isFocused());
  setContent(context, Panel());
  CHECK(losses == 1);
  CHECK_FALSE(ref.get());
}

TEST_CASE("A portal escapes clipping but keeps logical ownership, identity and focus") {
  ui::Context context;
  context.resize({180, 120});
  ElementRef<ui::Panel> owner;
  ElementRef<ui::Portal> floating;
  ElementRef<ui::Label> button;
  int presses = 0;
  setContent(context, Panel(Panel(Portal(Label("Run").focusable(true).ref(button).css("height:30px"))
    .ref(floating).anchorRect({160, 100, 10, 10}).placement(Placement::Bottom)
    .css("width:80px;height:30px")).ref(owner).css("height:20px")
    .on<PointerDown>([&](auto&) { ++presses; })));
  context.layout();
  REQUIRE(floating.get());
  CHECK(floating.get()->parent() == owner.get());
  CHECK(floating.get()->localToGlobal({}) == ui::Vec2{100, 70});
  auto* original = button.get();
  context.dispatchEvent(ui::Input{ui::Action::Down, {110, 75}});
  CHECK(presses == 1);
  CHECK(original->isFocused());
  context.dispatchEvent(ui::Input{ui::Action::Up, {110, 75}});
  context.resize({300, 240});
  context.layout();
  CHECK(button.get() == original);
  CHECK(floating.get()->localToGlobal({}) == ui::Vec2{160, 110});
  owner.get()->setVisible(false);
  context.dispatchEvent(ui::Input{ui::Action::Down, {165, 115}});
  CHECK(presses == 1);
  CHECK_FALSE(original->isFocused());
  unmount(context);
  CHECK_FALSE(button.get());
}

TEST_CASE("Keyed popups retain content and refresh placement until unmounted") {
  ui::Context c;
  c.resize({200, 200});
  ElementRef<ui::Popup> ref;
  State<bool> open{true};
  auto view = [&](float gap) {
    return Popup(Element<Probe>())
      .key("options")
      .ref(ref)
      .bindOpen(open)
      .destination("options")
      .offset({0, gap})
      .alignment(PlacementAlignment::Start)
      .anchorRect({20, 30, 40, 10})
      .matchWidth(true)
      .css("height:30px");
  };
  setContent(c, Panel(view(2), Label("peer").key("peer")));
  c.layout();
  auto* first = ref.get();
  REQUIRE(first);
  CHECK(first->bounds().x == 20);
  CHECK(first->bounds().y == 42);
  CHECK(first->bounds().width == 40);
  CHECK(first->bounds().height == 30);
  open.set(false);
  c.update();
  CHECK_FALSE(first->isOpen());
  CHECK(Probe::live == 1);
  open.set(true);
  setContent(c, Panel(Label("peer").key("peer"), view(7)));
  c.layout();
  CHECK(ref.get() == first);
  CHECK(first->bounds().y == 47);
  unmount(c);
  c.layout();
  CHECK_FALSE(ref.get());
  CHECK(Probe::live == 0);
}
