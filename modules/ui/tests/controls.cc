#include <ladybyte/ui/declarative.h>

#include <catch2/catch_test_macros.hpp>
using namespace ladybyte;
using namespace ladybyte::ui;

namespace {
  void click(Context& context, Vec2 point) {
    context.dispatchEvent(Input{Action::Down, point});
    context.dispatchEvent(Input{Action::Up, point});
  }

  Vec2 center(const Element& element) {
    auto r = element.bounds();
    return {r.x + r.width / 2, r.y + r.height / 2};
  }

  void paint(Context& context) {
    graphics::DisplayList list;
    graphics::Canvas canvas(list);
    context.paint(canvas);
    CHECK_FALSE(list.empty());
    CHECK_FALSE(context.needsRedraw());
  }
}  // namespace

TEST_CASE("Toggles activate on release or keyboard and respect cancellation and disabled parents") {
  Context context;
  auto& panel = context.createElement<Panel>();
  auto& check = panel.createElement<CheckBox>("Remember");
  auto& toggle = panel.createElement<Switch>("Audio", true);
  context.resize({220, 200});
  paint(context);
  int changes = 0;
  auto connection = check.events.subscribe<CheckedChanged>([&](const auto& event) {
    ++changes;
    CHECK(event.checked == check.checked());
  });
  context.dispatchEvent(Input{Action::Down, center(check)});
  context.dispatchEvent(Input{Action::Up, center(toggle)});
  CHECK_FALSE(check.checked());
  click(context, center(check));
  CHECK(check.state().checked);
  CHECK(changes == 1);
  CHECK(context.needsRedraw());
  CHECK_FALSE(context.needsLayout());
  paint(context);
  context.dispatchEvent(Input{Action::KeyDown, {}, 32, true});
  CHECK(changes == 1);
  context.dispatchEvent(Input{Action::KeyDown, {}, 32});
  CHECK_FALSE(check.checked());
  CHECK(changes == 2);
  check.setChecked(true);
  CHECK(changes == 2);
  click(context, center(toggle));
  CHECK_FALSE(toggle.checked());
  panel.setEnabled(false);
  click(context, center(check));
  CHECK(changes == 2);
  CHECK(check.checked());
}

TEST_CASE("Radio groups are exclusive among siblings and survive reparenting") {
  Context context;
  auto& root = context.createElement<Panel>();
  auto& a = root.createElement<RadioButton>("A", true);
  auto& b = root.createElement<RadioButton>("B");
  auto& other = root.createElement<RadioButton>("Other");
  other.setGroup("other");
  other.setChecked(true);
  auto& nested = root.createElement<Panel>();
  auto& child = nested.createElement<RadioButton>("Child", true);
  context.resize({240, 300});
  context.layout();
  click(context, center(b));
  CHECK_FALSE(a.checked());
  CHECK(b.checked());
  CHECK(other.checked());
  CHECK(child.checked());
  click(context, center(b));
  CHECK(b.checked());
  root.add(nested.remove(child));
  CHECK_FALSE(b.checked());
  CHECK(child.checked());
  child.setGroup("other");
  CHECK_FALSE(other.checked());
}

TEST_CASE("Slider capture, numeric bounds and keyboard events") {
  Context context;
  auto& slider = context.createElement<Slider>();
  slider.setRange(-10, 10, 2);
  context.resize({240, 40});
  int count = 0;
  auto connection = slider.events.subscribe<ValueChanged>([&](const auto& e) {
    ++count;
    CHECK(e.value == slider.value());
  });
  slider.setValue(-50);
  CHECK(slider.value() == -10);
  context.dispatchEvent(Input{Action::Down, {120, 20}});
  CHECK(slider.value() == 0);
  context.dispatchEvent(Input{Action::Move, {300, 20}});
  CHECK(slider.value() == 10);
  context.dispatchEvent(Input{Action::Up, {310, 20}});
  CHECK(count == 2);
  context.dispatchEvent(Input{Action::KeyDown, {}, 0x40000050});
  CHECK(slider.value() == 8);
  context.dispatchEvent(Input{Action::KeyDown, {}, 0x4000004a});
  CHECK(slider.value() == -10);
  CHECK_THROWS_AS(slider.setRange(3, 3), std::invalid_argument);
  CHECK_THROWS_AS(slider.setRange(4, 2), std::invalid_argument);
  CHECK_THROWS_AS(slider.setRange(0, 1, 0), std::invalid_argument);
  CHECK_THROWS_AS(slider.setValue(std::numeric_limits<double>::quiet_NaN()), std::invalid_argument);
  CHECK(slider.range().minimum == -10);
  paint(context);
}

TEST_CASE("SpinBox applies a step only for matching press and release") {
  Context context;
  auto& spin = context.createElement<SpinBox>();
  spin.setRange(0, 1, 0.25);
  context.resize({200, 40});
  paint(context);
  click(context, {180, 20});
  CHECK(spin.value() == 0.25);
  context.dispatchEvent(Input{Action::Down, {20, 20}});
  context.dispatchEvent(Input{Action::Up, {180, 20}});
  CHECK(spin.value() == 0.25);
  context.dispatchEvent(Input{Action::KeyDown, {}, 0x40000052});
  CHECK(spin.value() == 0.5);
  click(context, {20, 20});
  CHECK(spin.value() == 0.25);
  paint(context);
}

TEST_CASE("ComboBox dropdown owns its choices and closes on selection or cancellation") {
  Context context;
  auto& root = context.createElement<Panel>();
  auto& combo = root.createElement<ComboBox>();
  combo.setItems({"A", "B", "C"});
  combo.setCss("height: 52px");
  auto& behind = root.createElement<Button>("Covered");
  int clicks = 0;
  auto clickConnection = behind.clicked.subscribe<Clicked>([&](const auto&) {
    ++clicks;
  });
  int selected = -1;
  auto connection = combo.events.subscribe<SelectionChanged>([&](const auto& e) {
    selected = e.index;
  });
  context.resize({230, 220});
  context.layout();
  click(context, center(combo));
  REQUIRE(combo.isOpen());
  paint(context);
  CHECK(combo.bounds().height == 52);
  click(context, center(behind));
  CHECK(selected == 0);
  CHECK(clicks == 0);
  CHECK_FALSE(combo.isOpen());
  context.dispatchEvent(Input{Action::KeyDown, {}, 32});
  context.dispatchEvent(Input{Action::KeyDown, {}, 0x40000051});
  CHECK(selected == 0);
  context.dispatchEvent(Input{Action::KeyDown, {}, 13});
  CHECK(selected == 1);
  click(context, center(combo));
  context.dispatchEvent(Input{Action::KeyDown, {}, 27});
  CHECK_FALSE(combo.isOpen());
  click(context, center(combo));
  combo.setVisible(false);
  CHECK_FALSE(combo.isOpen());
  combo.setItems({});
  CHECK(combo.selectedIndex() == -1);
  CHECK_THROWS_AS(combo.setSelectedIndex(0), std::out_of_range);
  CHECK_THROWS_AS(combo.setSelectedIndex(-2), std::out_of_range);
}

TEST_CASE("Progress and divider are passive, styled elements") {
  Context context;
  auto& root = context.createElement<Panel>();
  auto& bar = root.createElement<ProgressBar>();
  auto& divider = root.createElement<Separator>();
  context.setStyleSheet("progressbar {height: 20px} separator {color: #123} checkbox {padding: 0} "
                        "radiobutton {padding: 1px} switch {padding: 2px} slider {width: 10px} "
                        "spinbox {width: 50px} combobox {width: 40px}");
  context.resize({240, 180});
  bar.setValue(120);
  CHECK(bar.value() == 100);
  paint(context);
  CHECK(bar.bounds().height == 20);
  CHECK(divider.bounds().height == 1);
  CHECK_FALSE(bar.interactive());
  CHECK_FALSE(divider.interactive());
  divider.setOrientation(Orientation::Vertical);
  context.layout();
  CHECK(divider.desired().width == 1);
  bar.setValue(50);
  CHECK(context.needsRedraw());
  CHECK_FALSE(context.needsLayout());
}

TEST_CASE("Declarative controls apply constraints first and detach reactive subscriptions") {
  namespace d = ui::declarative;
  Context context;
  d::State<int> value{150};
  d::State<bool> checked{true};
  d::ElementRef<ProgressBar> progress;
  d::ElementRef<CheckBox> check;
  d::ElementRef<ComboBox> combo;
  d::setContent(context,
    d::Panel(d::ProgressBar().bindValue(value).range({100, 200}).ref(progress),
      d::CheckBox("Active").bindChecked(checked).ref(check),
      d::ComboBox().selectedIndex(1).items({"A", "B"}).ref(combo),
      d::Separator(Orientation::Horizontal)));
  REQUIRE(progress.get());
  REQUIRE(check.get());
  REQUIRE(combo.get());
  CHECK(progress.get()->value() == 150);
  CHECK(check.get()->checked());
  CHECK(combo.get()->selectedIndex() == 1);
  value.set(199);
  checked.set(false);
  context.update();
  CHECK(progress.get()->value() == 199);
  CHECK_FALSE(check.get()->checked());
  d::unmount(context);
  CHECK_FALSE(check.get());
  CHECK_FALSE(progress.get());
  value.set(200);
  context.update();
}

TEST_CASE("SpinBox keyboard entry commits once and discards cancelled or incomplete numbers") {
  Context context;
  auto& spin = context.createElement<SpinBox>();
  context.resize({240, 40});
  spin.setRange(-10, 10);
  int changes = 0;
  auto connection = spin.events.subscribe<ValueChanged>([&](const auto&) {
    ++changes;
  });
  click(context, {120, 20});
  auto type = [&](std::string_view input) {
    for (char ch : input) {
      context.dispatchEvent(Input{Action::KeyDown, {}, static_cast<unsigned char>(ch)});
    }
  };
  type("-2.6\b5");
  CHECK(spin.value() == 0);
  type("\r");
  CHECK(spin.value() == -2.5);
  type("9\033-\r");
  CHECK(changes == 1);
  type("4");
  spin.setEnabled(false);
  spin.setEnabled(true);
  click(context, {120, 20});
  type("2\r");
  CHECK(spin.value() == 2);
  type("99\r");
  CHECK(spin.value() == 10);
  CHECK(changes == 3);
}

TEST_CASE("ComboBox limits its popup to the available side and scrolls to the highlighted item") {
  Context context;
  auto& panel = context.createElement<Panel>();
  panel.createElement<Label>("Above").setCss("height: 80px");
  auto& combo = panel.createElement<ComboBox>();
  combo.setItems({"A", "B", "C", "D", "E", "F", "G", "H", "I"});
  context.resize({200, 120});
  context.layout();
  click(context, center(combo));
  REQUIRE(combo.isOpen());
  context.dispatchEvent(Input{Action::KeyDown, {}, 0x4000004d});
  paint(context);
  click(context, {10, 75});
  CHECK(combo.selectedIndex() == 8);
  click(context, center(combo));
  REQUIRE(combo.isOpen());
  panel.remove(combo);
  paint(context);
}
