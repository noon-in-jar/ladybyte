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

TEST_CASE("TextInput validates graphemes, retains failed cuts and masks copied text") {
  Context context;
  context.resize({90, 32});
  auto& input = context.createElement<TextInput>();
  input.setCss("padding: 2px; placeholder-color: #123456");
  CHECK(input.style().placeholder.red == 18);
  input.setMaxLength(2);
  input.setValidator([](std::string_view value) { return !value.contains('!'); });
  REQUIRE(input.requestFocus());
  int edits = 0, submits = 0;
  auto change = input.events.subscribe<TextChanged>([&](auto&) { ++edits; });
  auto submit = input.events.subscribe<Submitted>([&](auto&) { ++submits; });
  auto type = [&](std::string value) {
    Input event{Action::Text};
    event.text = std::move(value);
    context.dispatchEvent(event);
  };
  auto key = [&](unsigned code, bool ctrl = false) {
    context.dispatchEvent(Input{Action::KeyDown, {}, code, false, {.ctrl = ctrl}});
  };
  type("!");
  type("👩‍💻");
  type("\ne\xcc\x81");
  type("z");
  CHECK(input.value() == "👩‍💻e\xcc\x81");
  CHECK(edits == 2);
  key(8);
  CHECK(input.value() == "👩‍💻");
  key('z', true);
  CHECK(input.value() == "👩‍💻e\xcc\x81");
  key('a', true);
  std::string copied;
  context.writeClipboard = [&](auto text) {
    copied = text;
    return false;
  };
  key('x', true);
  CHECK(copied == input.value());
  REQUIRE_FALSE(input.value().empty());
  input.setPassword(true);
  copied.clear();
  key('c', true);
  CHECK(copied.empty());
  paint(context);
  input.setReadOnly(true);
  type("a");
  CHECK(input.value() == "👩‍💻e\xcc\x81");
  key(13);
  CHECK(submits == 1);
  input.setEnabled(false);
  CHECK_FALSE(input.isFocused());
}

TEST_CASE("TextArea scrolls to the caret, handles Tab and cancels pending blink on removal") {
  Context context;
  context.resize({70, 38});
  std::function<void()> pending;
  context.schedule = [&](auto delay, auto callback) {
    CHECK(delay == std::chrono::milliseconds(500));
    pending = std::move(callback);
  };
  auto& input = context.createElement<TextArea>();
  input.setAcceptTab(true);
  REQUIRE(input.requestFocus());
  input.setValue("first\nsecond\nthird\nfourth");
  context.dispatchEvent(Input{Action::KeyDown, {}, 13});
  context.dispatchEvent(Input{Action::KeyDown, {}, 9});
  REQUIRE(input.value().ends_with("\n\t"));
  paint(context);
  CHECK(input.scrollOffset().y > 0);
  REQUIRE(pending);
  std::exchange(pending, {})();
  CHECK(context.needsRedraw());
  context.setRoot({});
  REQUIRE(pending);
  std::exchange(pending, {})();
  CHECK_FALSE(pending);
}

TEST_CASE("Scroll bars share panel extents and honor capture, track and keyboard") {
  Context context;
  context.resize({100, 100});
  auto& root = context.createElement<Panel>();
  root.setScrollable(true);
  auto& body = root.createElement<Element>();
  body.setCss("height:400px");
  auto& bar = root.createElement<ScrollBar>();
  context.layout();
  CHECK(body.bounds().width == 88);
  CHECK(bar.thumb().height == 25);
  context.dispatchEvent(Input{Action::Down, {95, 10}});
  context.dispatchEvent(Input{Action::Move, {190, 85}});
  context.dispatchEvent(Input{Action::Up, {190, 85}});
  CHECK(root.scrollOffset().y == 300);
  CHECK(bar.thumb().y == 75);
  click(context, {95, 5});
  CHECK(root.scrollOffset().y == 200);
  context.dispatchEvent(Input{Action::KeyDown, {}, 0x4000004a});
  CHECK(root.scrollOffset().y == 0);
  bar.setOverlay(true);
  context.layout();
  CHECK(body.bounds().width == 100);
  body.setCss("height:10px");
  context.layout();
  CHECK(bar.thumb().empty());
  CHECK_FALSE(bar.interactive());
}

TEST_CASE("Nested scrolling hands off at the limit and reveals a descendant") {
  Context context;
  context.resize({100, 100});
  auto& root = context.createElement<Panel>();
  root.setScrollable(true);
  auto& inner = root.createElement<Panel>();
  inner.setScrollable(true);
  inner.setCss("height:80px; width:80px");
  inner.createElement<Element>().setCss("height:160px");
  auto& target = inner.createElement<Button>("End");
  target.setCss("height:40px");
  root.createElement<Element>().setCss("height:200px");
  context.layout();
  REQUIRE(target.scrollIntoView());
  CHECK(inner.scrollOffset().y == 120);
  context.layout();
  CHECK(target.bounds().y == 40);
  context.dispatchEvent(Input{Action::Wheel, {5, 5}, 0, false, {}, {0, 20}});
  CHECK(root.scrollOffset().y == 20);
  CHECK(inner.scrollOffset().y == 120);
}

TEST_CASE("Nested modal dialogs block background actions and restore focus on result") {
  Context context;
  context.resize({320, 240});
  auto& root = context.createElement<Panel>();
  auto& behind = root.createElement<Button>("Behind");
  int clicks = 0;
  auto connection = behind.clicked.subscribe<Clicked>([&](auto&) { ++clicks; });
  REQUIRE(behind.requestFocus());
  auto& first = root.createElement<Dialog>();
  first.setModal(true);
  auto& accept = first.createElement<Button>("Confirm");
  auto& second = first.createElement<Dialog>();
  second.setModal(true);
  auto& choice = second.createElement<Button>("Continue");
  first.setOpen(true);
  REQUIRE(accept.isFocused());
  second.setOpen(true);
  REQUIRE(choice.isFocused());
  CHECK_FALSE(behind.requestFocus());
  context.dispatchEvent(Input{Action::KeyDown, {}, 9});
  CHECK(choice.isFocused());
  click(context, {5, 5});
  CHECK(clicks == 0);
  CHECK(second.isOpen());
  second.finish(42);
  CHECK(second.result() == 42);
  CHECK(accept.isFocused());
  context.dispatchEvent(Input{Action::KeyDown, {}, 27});
  CHECK_FALSE(first.isOpen());
  CHECK(behind.isFocused());
  click(context, {5, 5});
  CHECK(clicks == 1);
}

TEST_CASE("Tooltip delays, pointer dismissal and detach use cancellable UI callbacks") {
  using namespace std::chrono_literals;
  Context context;
  context.resize({200, 150});
  std::vector<std::function<void()>> timers;
  context.schedule = [&](auto delay, auto fn) {
    CHECK((delay == 500ms || delay == 50ms));
    timers.push_back(std::move(fn));
  };
  auto& root = context.createElement<Panel>();
  auto& hint = root.createElement<Tooltip>();
  hint.setHideDelay(50ms);
  auto& button = hint.createElement<Button>("Save");
  auto& body = hint.createElement<TooltipContent>();
  body.createElement<Label>("Ctrl + S");
  context.layout();
  context.dispatchEvent(Input{Action::Move, center(button)});
  REQUIRE(timers.size() == 1);
  CHECK_FALSE(body.showing());
  timers.back()();
  CHECK(body.showing());
  context.dispatchEvent(Input{Action::Move, {190, 140}});
  REQUIRE(timers.size() == 2);
  CHECK(body.showing());
  timers.back()();
  CHECK_FALSE(body.showing());
  REQUIRE(button.requestFocus());
  REQUIRE(timers.size() == 3);
  timers.back()();
  CHECK(body.showing());
  click(context, center(button));
  CHECK_FALSE(body.showing());
  context.dispatchEvent(Input{Action::Move, {190, 140}});
  context.dispatchEvent(Input{Action::Move, center(button)});
  button.setEnabled(false);
  timers.back()();
  CHECK_FALSE(body.showing());
  button.setEnabled(true);
  context.dispatchEvent(Input{Action::Move, center(button)});
  root.remove(hint);
  timers.back()();
  CHECK_FALSE(context.focusManager().focused());
}
