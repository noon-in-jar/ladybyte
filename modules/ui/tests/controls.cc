#include <ladybyte/ui/declarative.h>

#include <catch2/catch_test_macros.hpp>
#include <ranges>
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

TEST_CASE("Mixed checkbox state is independent of checkedness and clears on genuine activation") {
  Context context;
  auto& root=context.createElement<Panel>();
  auto& check=root.createElement<CheckBox>("Mixed");
  check.setId("mixed");
  auto& label=root.createElement<Label>("Associated");
  label.setLabelFor("mixed");
  auto& ordinary=root.createElement<Switch>("Ordinary");
  context.setStyleSheet("CheckBox:indeterminate {border-radius:19px} "
    "Panel:has(> CheckBox:indeterminate) {border-radius:23px} "
    "CheckBox[checked]:indeterminate {border-radius:29px} CheckBox:checked:indeterminate {border-radius:99px} Switch:indeterminate {border-radius:99px}");
  context.resize({240,300});context.layout();
  int events=0;
  auto connection=check.events.subscribe<CheckedChanged>([&](const auto& event){
    CHECK(event.checked==check.checked());CHECK_FALSE(check.indeterminate());++events;
  });
  check.setIndeterminate(true);
  CHECK(check.state().indeterminate);CHECK_FALSE(check.checked());CHECK(events==0);
  CHECK(check.style().radius==19);CHECK(root.style().radius==23);
  CHECK(ordinary.style().radius!=99);
  check.setChecked(true);
  CHECK(check.indeterminate());CHECK(check.style().radius==29);CHECK(events==0);
  paint(context);
  click(context,center(check));CHECK_FALSE(check.checked());CHECK_FALSE(check.indeterminate());CHECK(events==1);
  CHECK(check.style().radius!=19);CHECK(root.style().radius!=23);
  check.setIndeterminate(true);check.setEnabled(false);context.layout();
  click(context,center(check));CHECK(check.indeterminate());CHECK(events==1);
  check.setEnabled(true);context.layout();
  click(context,center(label));CHECK(check.checked());CHECK_FALSE(check.indeterminate());CHECK(events==2);
  check.setIndeterminate(true);REQUIRE(check.requestFocus());
  context.dispatchEvent(Input{Action::KeyDown,{},32,true});CHECK(check.indeterminate());CHECK(events==2);
  context.dispatchEvent(Input{Action::KeyDown,{},32});CHECK_FALSE(check.indeterminate());CHECK(events==3);

  namespace d=ui::declarative;
  Context reactive;
  d::State<bool> mixed{true};d::ElementRef<CheckBox> ref;
  d::setContent(reactive,d::Panel(d::CheckBox("Bound").bindIndeterminate(mixed).ref(ref)));
  CHECK(ref.get()->indeterminate());mixed.set(false);reactive.update();CHECK_FALSE(ref.get()->indeterminate());
}

TEST_CASE("Checkbox and radio defaults remain independent of live selections") {
  Context context;
  auto& root=context.createElement<Panel>();
  auto& check=root.createElement<CheckBox>("Initial",true);
  auto& radio=root.createElement<RadioButton>("Initial",true);
  auto& other=root.createElement<RadioButton>("Other");
  auto& toggle=root.createElement<Switch>("Not a default",true);
  context.setStyleSheet("CheckBox:default {border-radius:17px} CheckBox:default:checked {border-radius:23px} "
    "RadioButton:default {border-radius:19px} Panel:has(> RadioButton:default:checked) {padding:8px} Switch:default {border-radius:99px}");
  context.resize({240,300});context.layout();
  CHECK((check.defaultChecked()&&check.checked()));CHECK(check.style().radius==23);
  CHECK((radio.defaultChecked()&&radio.checked()));CHECK(radio.style().radius==19);
  CHECK(root.style().padding.left==8);CHECK(toggle.style().radius!=99);
  int changes=0;
  auto c=check.events.subscribe<CheckedChanged>([&](const auto&){++changes;});
  click(context,center(check));CHECK((!check.checked()&&check.defaultChecked()));
  CHECK(check.style().radius==17);CHECK(changes==1);
  check.setIndeterminate(true);
  CHECK((check.style().radius==17&&check.state().defaultControl));
  check.setDefaultChecked(false);
  CHECK((check.state().indeterminate&&!check.defaultChecked()));CHECK(changes==1);
  CHECK(check.style().radius!=17);
  context.layout();click(context,center(other));
  CHECK((other.checked()&&!other.defaultChecked()));CHECK((!radio.checked()&&radio.defaultChecked()));
  CHECK(radio.style().radius==19);CHECK(root.style().padding.left!=8);
  other.setDefaultChecked(true);
  CHECK((other.checked()&&other.defaultChecked()));CHECK(root.style().padding.left==8);
  CHECK(radio.defaultChecked()); // an authored default never excludes a peer
  radio.setDefaultChecked(false);CHECK((!radio.checked()&&!radio.defaultChecked()));
  namespace d=ui::declarative;
  Context reactive;
  d::State<bool> initial{true},live{false};d::ElementRef<CheckBox> ref;
  d::setContent(reactive,d::Panel(d::CheckBox("Bound").bindDefaultChecked(initial).bindChecked(live).ref(ref)));
  CHECK((ref.get()->defaultChecked()&&!ref.get()->checked()));
  live.set(true);reactive.update();CHECK((ref.get()->defaultChecked()&&ref.get()->checked()));
  initial.set(false);reactive.update();CHECK((!ref.get()->defaultChecked()&&ref.get()->checked()));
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

TEST_CASE("Unknown progress is explicit, passive and schedules only presented frames") {
  Context context;
  auto& root=context.createElement<Panel>();
  auto& progress=root.createElement<ProgressBar>();
  auto& meter=root.createElement<Meter>();
  context.setStyleSheet("ProgressBar:indeterminate {border-radius:19px} "
    "Panel:has(> ProgressBar:indeterminate) {padding:8px} Meter:indeterminate {border-radius:99px}");
  context.resize({240,180});
  const auto now=Context::AnimationClock::time_point{}+std::chrono::seconds(1);
  context.advanceAnimations(now);
  paint(context);
  CHECK(progress.value()==0);CHECK_FALSE(progress.indeterminate());
  CHECK(context.animationDeadline()==Context::AnimationClock::time_point::max());
  int events=0;
  auto connection=progress.events.subscribe<ValueChanged>([&](const auto&){++events;});
  progress.setIndeterminate(true);
  CHECK(progress.state().indeterminate);CHECK(progress.style().radius==19);
  CHECK(root.style().padding.left==8);
  CHECK(meter.style().radius!=99);
  progress.setValue(60);progress.setRange(10,110);
  CHECK(progress.value()==60);CHECK(progress.indeterminate());CHECK(events==0);
  auto segment=[&] {
    graphics::DisplayList list;graphics::Canvas canvas(list);
    context.paint(canvas);
    list.clear();progress.paint(canvas);
    const auto foreground=progress.style().foreground;
    // The final foreground rectangle is the moving segment.
    for(const auto& command:list.commands() | std::views::reverse)
      if(auto* rect=std::get_if<graphics::DrawRect>(&command);
         rect&&rect->paint.color==foreground)
        return rect->rect;
    FAIL("No activity segment drawn");
    return Rect{};
  };
  const auto before=segment();
  CHECK(context.animationDeadline()>now);
  CHECK(context.animationDeadline()!=Context::AnimationClock::time_point::max());
  context.advanceAnimations(context.animationDeadline());CHECK(context.needsRedraw());
  const auto after=segment();
  CHECK(before.x!=after.x);CHECK(before.width==after.width);
  progress.setVisible(false);paint(context);
  CHECK(context.animationDeadline()==Context::AnimationClock::time_point::max());
  progress.setVisible(true);paint(context);
  CHECK(context.animationDeadline()!=Context::AnimationClock::time_point::max());
  progress.setIndeterminate(false);paint(context);
  CHECK(progress.value()==60);CHECK_FALSE(progress.state().indeterminate);
  CHECK(root.style().padding.left!=8);
  CHECK(context.animationDeadline()==Context::AnimationClock::time_point::max());
  progress.setIndeterminate(true);paint(context);
  root.remove(progress);paint(context);
  CHECK(context.animationDeadline()==Context::AnimationClock::time_point::max());
  namespace d=ui::declarative;
  Context reactive;
  d::State<bool> unknown{true};d::State<double> value{40};d::ElementRef<ProgressBar> ref;
  d::setContent(reactive,d::Panel(d::ProgressBar().bindIndeterminate(unknown).bindValue(value).ref(ref)));
  CHECK(ref.get()->indeterminate());value.set(55);reactive.update();
  CHECK(ref.get()->value()==55);CHECK(ref.get()->indeterminate());
  unknown.set(false);reactive.update();CHECK_FALSE(ref.get()->indeterminate());
  CHECK(ref.get()->value()==55);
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
  input.setValidator([](std::string_view value) {
    return !value.contains('!');
  });
  REQUIRE(input.requestFocus());
  int edits = 0, submits = 0;
  auto change = input.events.subscribe<TextChanged>([&](auto&) {
    ++edits;
  });
  auto submit = input.events.subscribe<Submitted>([&](auto&) {
    ++submits;
  });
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
  auto connection = behind.clicked.subscribe<Clicked>([&](auto&) {
    ++clicks;
  });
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

TEST_CASE("Destination order, priority and raises share paint and hit order") {
  struct Layer : Portal {
      int id;
      std::vector<int>& log;

      Layer(int id, std::vector<int>& log)
        : id(id),
          log(log) {
        setCss("width:60px;height:60px");
      }

      void paint(graphics::Canvas&) const override {
        log.push_back(id);
      }

      bool onEvent(const Input& e) override {
        if (e.action == Action::Down) {
          log.push_back(-id);
        }
        return true;
      }
  };

  Context context;
  context.resize({200, 200});
  auto& root = context.createElement<Panel>();
  std::vector<int> log;
  auto& a = root.createElement<Layer>(1, log);
  auto& b = root.createElement<Layer>(2, log);
  auto check = [&](std::vector<int> expected) {
    log.clear();
    graphics::DisplayList list;
    graphics::Canvas canvas(list);
    context.paint(canvas);
    click(context, {10, 10});
    CHECK(log == expected);
  };
  check({1, 2, -2});
  a.setPriority(10);
  check({2, 1, -1});
  b.setDestination("alerts");
  context.registerDestination("alerts", {.order = 1});
  CHECK(context.destinations().contains("alerts"));
  check({1, 2, -2});
  context.registerDestination("alerts", {.order = 1, .passThrough = true});
  check({1, 2, -1});
  CHECK(context.removeDestination("alerts"));
  CHECK_FALSE(context.removeDestination(""));
  check({2, 1, -1});
  b.bringToFront();
  check({1, 2, -2});
  auto& child = b.createElement<Layer>(3, log);
  child.setPriority(-100);
  check({1, 2, 3, -3});
  child.setInteractive(false);
  check({1, 2, 3, -2});
}

TEST_CASE("Portal placements use logical edges, fallbacks and padded constraints") {
  Context c;
  c.resize({200, 150});
  auto& p = c.createElement<Portal>();
  p.setCss("width:60px;height:30px");
  p.setAnchorRect({80, 60, 30, 20});
  p.setViewportPadding(5);
  p.setOffset({2, 6});
  p.setAlignment(PlacementAlignment::End);
  p.setPlacement(Placement::Bottom);
  c.layout();
  CHECK(p.bounds().x == 52);
  CHECK(p.bounds().y == 86);
  CHECK(p.bounds().width == 60);
  CHECK(p.bounds().height == 30);
  p.setPlacement(Placement::Left);
  p.setAlignment(PlacementAlignment::Center);
  c.layout();
  CHECK(p.bounds().x == 14);
  CHECK(p.bounds().y == 57);
  CHECK(p.bounds().width == 60);
  CHECK(p.bounds().height == 30);
  p.setAnchorRect({10, 124, 30, 12});
  p.setPlacement(Placement::Bottom);
  p.setFallbacks({Placement::Left, Placement::Right, Placement::Top});
  c.layout();
  CHECK(p.bounds().x == 46);
  CHECK(p.bounds().y == 115);
  CHECK(p.bounds().width == 60);
  CHECK(p.bounds().height == 30);
  p.setFlip(false);
  p.setFitAvailable(true);
  p.setMatchWidth(true);
  c.layout();
  CHECK(p.bounds().x == 12);
  CHECK(p.bounds().y == 142);
  CHECK(p.bounds().width == 30);
  CHECK(p.bounds().height == 3);
  c.resize({100, 200});
  p.setMatchHeight(true);
  c.layout();
  CHECK(p.bounds().x == 12);
  CHECK(p.bounds().y == 142);
  CHECK(p.bounds().width == 30);
  CHECK(p.bounds().height == 12);
  CHECK_THROWS_AS(p.setViewportPadding(-1), std::invalid_argument);
}

TEST_CASE("Anchors track scrolling, resizing, hiding and destruction") {
  Context c;
  c.resize({200, 160});
  auto& root = c.createElement<Panel>();
  root.setScrollable(true);
  auto& spacer = root.createElement<Panel>();
  spacer.setCss("height:50px");
  auto* anchor = &root.createElement<Button>("Pick");
  anchor->setCss("height:24px");
  root.createElement<Panel>().setCss("height:250px");
  auto& popup = root.createElement<Popup>();
  popup.setAnchor([anchor] {
    return anchor;
  });
  popup.setCss("width:80px;height:30px");
  int removed = 0;
  auto closed = popup.events.subscribe<Closed>([&](const Closed& e) {
    CHECK(e.reason == DismissReason::AnchorRemoved);
    ++removed;
  });
  popup.setOpen(true);
  c.layout();
  CHECK(popup.bounds().y == 74);
  REQUIRE(root.scrollTo({0, 20}));
  c.layout();
  CHECK(popup.bounds().y == 54);
  anchor->setCss("height:40px");
  c.layout();
  CHECK(popup.bounds().y == 70);
  anchor->setVisible(false);
  c.layout();
  CHECK_FALSE(popup.isOpen());
  anchor->setVisible(true);
  popup.setOpen(true);
  root.remove(*anchor);
  c.layout();
  CHECK(removed == 2);
}

TEST_CASE("Nested dismissal consumes one level and retained exits have no input") {
  Context c;
  c.resize({300, 200});
  auto& root = c.createElement<Panel>();
  auto& behind = root.createElement<Button>("Behind");
  auto& parent = root.createElement<Popup>();
  parent.setAnchorRect({100, 40, 0, 0});
  parent.setCss("width:100px;height:80px");
  auto& first = parent.createElement<Button>("First");
  auto& child = parent.createElement<Popup>();
  child.setAnchorRect({120, 90, 0, 0});
  child.setCss("width:80px;height:30px");
  auto& last = child.createElement<Button>("Last");
  parent.setFocusOnOpen(true);
  child.setFocusOnOpen(true);
  child.setDeferExit(true);
  int clicks = 0;
  auto connection = behind.clicked.subscribe<Clicked>([&](auto&) {
    ++clicks;
  });
  std::vector<DismissReason> reasons;
  auto closed = child.events.subscribe<Closed>([&](const Closed& e) {
    reasons.push_back(e.reason);
    CHECK_THROWS_AS(parent.remove(child), std::logic_error);
  });
  REQUIRE(behind.requestFocus());
  parent.setOpen(true);
  child.setOpen(true);
  REQUIRE(last.isFocused());
  click(c, {10, 10});
  CHECK(child.exiting());
  CHECK(first.isFocused());
  CHECK(parent.isOpen());
  CHECK(clicks == 0);
  child.setOpen(true);
  CHECK_FALSE(child.exiting());
  c.dispatchEvent(Input{Action::KeyDown, {}, 27});
  CHECK(parent.isOpen());
  child.finishExit();
  child.setOpen(true);
  parent.setOpen(false);
  CHECK_FALSE(child.isOpen());
  CHECK_FALSE(child.exiting());
  CHECK(behind.isFocused());
  CHECK(reasons
    == std::vector{DismissReason::OutsidePress,
      DismissReason::Escape,
      DismissReason::ParentClosed});
  parent.setForwardOutsidePress(true);
  parent.setOpen(true);
  click(c, {10, 10});
  CHECK(clicks == 1);
}

TEST_CASE("Raised nonmodal portals cannot bypass a modal or its focused descendants") {
  Context c;
  c.resize({300, 200});
  auto& root = c.createElement<Panel>();
  auto& dialog = root.createElement<Dialog>();
  dialog.setModal(true);
  auto& accept = dialog.createElement<Button>("Accept");
  auto& floating = root.createElement<Portal>();
  floating.setPriority(999);
  auto& background = floating.createElement<Button>("Background");
  int presses = 0;
  auto sub = background.events.subscribe<PointerDown>([&](auto&) {
    ++presses;
  });
  dialog.setOpen(true);
  floating.bringToFront();
  click(c, {10, 10});
  CHECK(presses == 0);
  CHECK(accept.isFocused());
  CHECK_FALSE(background.requestFocus());
  auto& other = root.createElement<Dialog>();
  other.setModal(true);
  auto& cancel = other.createElement<Button>("Cancel");
  other.setOpen(true);
  CHECK(cancel.isFocused());
  dialog.bringToFront();
  CHECK(accept.isFocused());
  c.dispatchEvent(Input{Action::KeyDown, {}, 27});
  CHECK_FALSE(dialog.isOpen());
  CHECK(cancel.isFocused());
}

TEST_CASE("A closing presentation paints without receiving releases or new presses") {
  Context c;
  c.resize({180, 120});
  auto& root = c.createElement<Panel>();
  auto& behind = root.createElement<Button>("Behind");
  auto& popup = root.createElement<Popup>();
  popup.setDeferExit(true);
  auto& button = popup.createElement<Button>("Inside");
  int frames = 0, releases = 0;
  popup.setPresentation([&](const Portal& layer, graphics::Canvas& canvas) {
    ++frames;
    canvas.translate({1, 1});
    layer.paint(canvas);
  });
  auto down = button.events.subscribe<PointerDown>([&](auto&) {
    popup.setOpen(false);
  });
  auto up = button.events.subscribe<PointerUp>([&](auto&) {
    ++releases;
  });
  popup.setOpen(true);
  click(c, {8, 8});
  CHECK(releases == 0);
  REQUIRE(popup.exiting());
  paint(c);
  CHECK(frames == 1);
  click(c, {8, 8});
  CHECK(behind.isFocused());
  popup.finishExit();
  paint(c);
  CHECK(frames == 1);
  down.disconnect();
  popup.setOpen(true);
  c.dispatchEvent(Input{Action::Down, {8, 8}});
  REQUIRE(button.hasPointerCapture());
  c.registerDestination("", {.interactive = false});
  c.dispatchEvent(Input{Action::Up, {8, 8}});
  CHECK_FALSE(button.hasPointerCapture());
  CHECK_FALSE(button.isFocused());
  CHECK(releases == 0);
}

TEST_CASE("A combo inside a dialog dismisses before the modal on Escape and outside press") {
  Context c;
  c.resize({300, 240});
  auto& dialog = c.createElement<Dialog>();
  dialog.setModal(true);
  auto& combo = dialog.createElement<ComboBox>(std::vector<std::string>{"A", "B"});
  dialog.setOpen(true);
  c.layout();
  click(c, center(combo));
  REQUIRE(combo.isOpen());
  c.dispatchEvent(Input{Action::KeyDown, {}, 27});
  CHECK_FALSE(combo.isOpen());
  CHECK(dialog.isOpen());
  click(c, center(combo));
  REQUIRE(combo.isOpen());
  click(c, {1, 1});
  CHECK_FALSE(combo.isOpen());
  CHECK(dialog.isOpen());
  CHECK(combo.isFocused());
}

TEST_CASE("A portal can anchor to a later floating sibling without stale geometry") {
  Context c;
  c.resize({320, 200});
  auto& root = c.createElement<Panel>();
  auto& follower = root.createElement<Popup>();
  auto& owner = root.createElement<Portal>();
  owner.setAnchorRect({80, 40, 0, 0});
  auto& target = owner.createElement<Button>("Actions");
  follower.setAnchor([&] {
    return &target;
  });
  follower.setCss("width:40px;height:20px");
  follower.setOpen(true);
  c.layout();
  CHECK(follower.bounds().x == 80);
  CHECK(follower.bounds().y == target.bounds().y + target.bounds().height);
  owner.setAnchorRect({100, 70, 0, 0});
  c.layout();
  CHECK(follower.bounds().x == 100);
  owner.setAnchor([&] {
    return &follower;
  });
  c.layout();
  CHECK_FALSE(follower.isOpen());
}

TEST_CASE("Popup event subscriptions and retained exits expire with their context") {
  std::weak_ptr<int> observed;
  core::EventConnection connection;
  {
    Context c;
    auto& p = c.createElement<Popup>();
    auto token = std::make_shared<int>(42);
    observed = token;
    connection = p.events.subscribe<Opened>([token](auto&) {
    });
    p.setOpen(true);
    p.setDeferExit(true);
    p.setOpen(false);
    REQUIRE(p.exiting());
  }
  CHECK(observed.expired());
  connection.disconnect();
}

TEST_CASE("Dropdowns retain focus through selection and cancel previews on Tab") {
  Context context;
  auto& panel = context.createElement<Panel>();
  auto& combo = panel.createElement<ComboBox>();
  auto& select = panel.createElement<Select>();
  context.resize({260, 360});
  for (ComboBox* field : std::array<ComboBox*,2>{&combo, &select}) {
    field->setItems({"One","Two"});
    field->setSelectedIndex(0);
    context.layout();
    click(context, center(*field));
    REQUIRE(field->isFocused());
    REQUIRE(field->isOpen());
    context.dispatchEvent(Input{Action::KeyDown, {}, 0x40000051});
    context.dispatchEvent(Input{Action::KeyDown, {}, 9});
    CHECK_FALSE(field->isOpen());
    CHECK_FALSE(field->isFocused());
    CHECK(field->selectedIndex() == 0);
    REQUIRE(field->requestFocus());
    context.dispatchEvent(Input{Action::KeyDown, {}, 0x40000051});
    CHECK(field->selectedIndex() == 1);
  }
}

TEST_CASE("Palette previews cancel on blur, commit once and keep keyboard focus") {
  Context context;
  auto& picker = context.createElement<ColorPicker>();
  context.resize({224,360});
  int changes = 0;
  auto connection = picker.events.subscribe<ColorChanged>([&](const auto& event) {
    CHECK(event.value == picker.value());
    ++changes;
  });
  picker.setValue({1,2,3});
  context.layout();
  click(context,center(picker));
  REQUIRE(picker.isOpen());
  REQUIRE(picker.isFocused());
  paint(context);
  picker.clearFocus();
  CHECK_FALSE(picker.isOpen());
  CHECK(picker.value() == Color{1,2,3});
  REQUIRE(picker.requestFocus());
  auto key = [&](unsigned code){ context.dispatchEvent(Input{Action::KeyDown,{},code}); };
  key(32);
  key(0x40000051);
  key(13);
  CHECK(picker.value() == Color{255,0,0});
  CHECK(picker.isFocused());
  key(13);
  key(13);
  CHECK(changes == 1);
  click(context,center(picker));
  click(context,{196,picker.bounds().height+14});
  CHECK(picker.value() == Color{255,255,255});
  CHECK(changes == 2);
  picker.setEnabled(false);
  CHECK_FALSE(picker.requestFocus());
}

TEST_CASE("Calendar clamps month navigation and only commits valid dates") {
  using namespace std::chrono;
  Context context;
  auto& picker = context.createElement<DatePicker>(2024y/January/31);
  context.resize({280,400});
  int changes = 0;
  auto connection = picker.events.subscribe<DateChanged>([&](const auto& event) {
    CHECK(event.value == picker.value());
    ++changes;
  });
  CHECK_THROWS_AS(picker.setValue(2023y/February/29),std::invalid_argument);
  CHECK_THROWS_AS(picker.setValue(0y/January/1),std::invalid_argument);
  context.layout();
  REQUIRE(picker.requestFocus());
  auto key = [&](unsigned code){ context.dispatchEvent(Input{Action::KeyDown,{},code}); };
  key(13);
  key(0x4000004e);
  paint(context);
  CHECK(picker.value() == 2024y/January/31);
  key(13);
  CHECK(picker.value() == 2024y/February/29);
  key(32);
  key(0x4000004f);
  key(27);
  CHECK_FALSE(picker.isOpen());
  CHECK(picker.value() == 2024y/February/29);
  click(context,center(picker));
  REQUIRE(picker.isFocused());
  float top = picker.bounds().height;
  click(context,{260,top+14});
  REQUIRE(picker.isOpen());
  click(context,{20,top+70});
  CHECK(picker.isOpen());
  click(context,{180,top+70});
  CHECK(picker.value() == 2024y/March/1);
  CHECK_FALSE(picker.isOpen());
  CHECK(changes == 2);
  picker.setValue(9999y/December/31);
  key(13);
  key(0x4000004f);
  key(13);
  CHECK(picker.value() == 9999y/December/31);
  CHECK(changes == 2);
  key(13);
  key(9);
  picker.setVisible(false);
  CHECK_FALSE(picker.isOpen());
  CHECK_FALSE(picker.isFocused());
}

TEST_CASE("Picker popups respect available room and cancel when the viewport shrinks") {
  Context context;
  auto& date = context.createElement<DatePicker>();
  context.setStyleSheet("datepicker { height: 40px }");
  context.resize({220, 130});
  context.layout();
  CHECK(date.bounds().height == 40);
  click(context, center(date));
  CHECK(date.isFocused());
  CHECK_FALSE(date.isOpen());
  context.resize({220, 300});
  context.layout();
  context.dispatchEvent(Input{Action::KeyDown, {}, 13});
  REQUIRE(date.isOpen());
  context.dispatchEvent(Input{Action::KeyDown, {}, 0x40000051});
  context.resize({220, 130});
  context.layout();
  CHECK_FALSE(date.isOpen());
  CHECK(date.value() == DatePicker::defaultValue);
}

TEST_CASE("Opt-in window panels reserve scrollbars only on overflowing axes") {
  Context context;
  context.resize({100,100});
  auto& root = context.createElement<Panel>();
  auto& content = root.createElement<Element>();
  content.setCss("width:300px;height:400px");
  context.layout();
  CHECK(root.scrollLimit() == (Vec2{0,0}));
  click(context, {96,95});
  CHECK(root.scrollOffset() == (Vec2{0,0}));

  root.setCss("overflow-x:hidden; overflow-y:auto");
  context.layout();
  CHECK(root.scrollLimit() == (Vec2{0,300}));
  CHECK(content.bounds().width == 88); // window reserves its 12px vertical gutter
  click(context, {96,95});
  CHECK(root.scrollOffset().y == 100);
  CHECK(root.scrollOffset().x == 0);

  root.setCss("overflow-y:hidden; overflow-x:auto");
  context.layout();
  CHECK(root.scrollLimit() == (Vec2{200,0}));
  CHECK(root.scrollOffset().y == 0);
  click(context, {95,96});
  CHECK(root.scrollOffset().x == 100);

  root.setCss("overflow:auto");
  context.layout();
  CHECK(root.scrollLimit() == (Vec2{212,312}));
  context.resize({600,600});
  context.layout();
  CHECK(root.scrollLimit() == (Vec2{0,0}));
  CHECK(root.scrollOffset() == (Vec2{0,0}));
  click(context, {596,595});
  CHECK(root.scrollOffset() == (Vec2{0,0}));
}

TEST_CASE("Scrollbar width CSS hides tracks without disabling scroll input") {
  Context context;
  context.resize({100,100});
  auto& root = context.createElement<Panel>();
  root.setCss("overflow-y:auto");
  auto& body = root.createElement<Element>();
  body.setCss("height:400px");
  context.layout();
  auto paintCount = [&]() {
    graphics::DisplayList list;
    graphics::Canvas canvas(list);
    context.paint(canvas);
    return list.commands().size();
  };
  const auto withTrack = paintCount();
  root.setCss("overflow-y:auto; scrollbar-width:none");
  context.layout();
  CHECK(paintCount() < withTrack);
  CHECK(root.scrollLimit() == (Vec2{0,300}));
  click(context, {96,95});
  CHECK(root.scrollOffset().y == 0);
  REQUIRE(context.dispatchEvent(Input{Action::Wheel, {12,12}, 0, false, {}, {0,50}}));
  CHECK(root.scrollOffset().y == 50);
  CHECK(root.scrollTo({0,0}));
  root.setCss("overflow-y:auto; scrollbar-width:thin");
  context.layout();
  click(context, {91,95});
  CHECK(root.scrollOffset().y == 0);
  click(context, {97,95});
  CHECK(root.scrollOffset().y == 100);
  root.setCss("overflow:hidden");
  context.layout();
  CHECK(root.scrollLimit() == (Vec2{0,0}));
  CHECK(root.scrollOffset() == (Vec2{0,0}));
  CHECK_THROWS_AS(root.setCss("scrollbar-width: huge"), std::invalid_argument);
  CHECK_THROWS_AS(root.setCss("overflow-y: invalid"), std::invalid_argument);
}

TEST_CASE("CSS scrollbar visibility also hides explicit tracks, not their scroll range") {
  Context context;
  context.resize({100,100});
  auto& root = context.createElement<Panel>();
  root.setScrollable(true);
  auto& body = root.createElement<Element>();
  body.setCss("height:400px");
  // The body is a passive test surface. A click that focuses an oversized
  // element can legitimately reveal it and reset the scroll position.
  body.setFocusable(false);
  auto& bar = root.createElement<ScrollBar>();
  context.layout();
  CHECK(bar.interactive());
  CHECK(body.bounds().width == 88);
  root.setCss("scrollbar-width:none");
  context.layout();
  CHECK_FALSE(bar.interactive());
  CHECK(bar.thumb().empty());
  CHECK(body.bounds().width == 100);
  CHECK(root.scrollLimit().y == 300);
  REQUIRE(root.scrollTo({0,50}));
  root.setCss("scrollbar-width:auto");
  context.layout();
  CHECK(bar.interactive());
  CHECK(root.scrollOffset().y == 50);
  // Hiding an explicitly supplied bar must not substitute an automatic one.
  bar.setVisible(false);
  context.layout();
  CHECK(body.bounds().width == 100);
  click(context, {96,95});
  CHECK(root.scrollOffset().y == 50);
}

TEST_CASE("Overflow longhands cascade independently and later shorthand resets both") {
  Context context;
  context.resize({100,100});
  context.setStyleSheet("panel {overflow:auto;} .vertical {overflow-x:hidden;}");
  auto& root = context.createElement<Panel>();
  root.createElement<Element>().setCss("width:300px;height:400px");
  root.setClasses({"vertical"});
  context.layout();
  CHECK(root.scrollLimit() == (Vec2{0,300}));
  root.setCss("overflow-y:hidden;overflow:auto;overflow-y:hidden");
  context.layout();
  CHECK(root.scrollLimit() == (Vec2{200,0}));
  root.setCss("overflow:hidden;overflow-y:auto");
  context.layout();
  CHECK(root.scrollLimit() == (Vec2{0,300}));
  root.setScrollable(true);
  context.layout();
  CHECK(root.scrollLimit() == (Vec2{212,312}));
  root.setScrollable(false);
  context.layout();
  CHECK(root.scrollLimit() == (Vec2{0,0}));
}

TEST_CASE("Root automatic tracks attach to the window viewport rather than workspace padding") {
  Context context;
  context.resize({160,140});
  context.setStyleSheet(":root {overflow:auto;} .workspace {padding:16px;border:2px solid red;}");
  auto& root = context.createElement<Panel>();
  root.setClasses({"workspace"});
  auto& body = root.createElement<Element>();
  body.setFocusable(false);
  body.setCss("width:300px;height:400px");
  context.layout();
  CHECK(body.bounds().x == 18);
  CHECK(root.scrollLimit() == (Vec2{188,308}));
  // The retired padded-right track must not intercept this point.
  click(context, {135,118});
  CHECK(root.scrollOffset() == (Vec2{0,0}));
  // Both axes reach their respective window edges even outside the content box.
  click(context, {159,120});
  CHECK(root.scrollOffset() == (Vec2{0,92}));
  click(context, {140,139});
  CHECK(root.scrollOffset() == (Vec2{112,92}));
  context.resize({180,160});
  context.layout();
  REQUIRE(root.scrollTo({0,0}));
  click(context, {179,140});
  CHECK(root.scrollOffset().y == 112);
  context.setStyleSheet(":root {overflow:auto;scrollbar-width:none;} .workspace {padding:16px;border:2px solid red;}");
  context.layout();
  click(context, {179,140});
  CHECK(root.scrollOffset().y == 112);
}

TEST_CASE("Nested automatic scrollbar hugs its own inner border independent of padding") {
  Context context;
  context.resize({300,300});
  auto& root = context.createElement<Panel>();
  auto& panel = root.createElement<Panel>();
  panel.setCss("width:100px;height:100px;padding:16px;border:2px solid red;overflow-y:auto;overflow-x:hidden");
  auto& body = panel.createElement<Element>();
  body.setFocusable(false);
  body.setCss("height:400px");
  context.layout();
  CHECK(panel.bounds().width == 100);
  CHECK(body.bounds().x == 18);
  CHECK(root.scrollLimit() == (Vec2{0,0}));
  // Inside the former padded track, then outside the nested border.
  click(context, {80,70});
  click(context, {99,95});
  CHECK(panel.scrollOffset().y == 0);
  click(context, {97,95});
  CHECK(panel.scrollOffset().y == 64);
  CHECK(root.scrollOffset() == (Vec2{0,0}));
}

namespace {
  // A deliberately width-sensitive content model observes the real measure
  // constraint as the window reserves and releases its scrollbar gutter.
  struct GutterProbe : Element {
    float measuredWidth{};
    Size measureContent(Size max, text::TextLayoutEngine&) override {
      measuredWidth = max.width;
      return {max.width, max.width < 160 ? 400.f : 250.f};
    }
  };
}

TEST_CASE("Custom root scrollbar size reserves width before measuring content") {
  Context context;
  context.resize({200,160});
  auto& root = context.createElement<Panel>();
  root.setCss("padding:16px;overflow-x:hidden;overflow-y:auto;scrollbar-size:24px");
  auto& body = root.createElement<GutterProbe>();
  body.setFocusable(false);
  context.layout();
  CHECK(body.bounds().x == 16);
  CHECK(body.bounds().width == 144);
  CHECK(body.measuredWidth == 144);
  CHECK(root.scrollLimit() == (Vec2{0,272}));
  click(context, {180,150});
  CHECK(root.scrollOffset().y == 128);

  // Hidden track restores width and remeasures text, yet wheel scrolling
  // remains enabled on the vertical axis.
  root.setCss("padding:16px;overflow-x:hidden;overflow-y:auto;scrollbar-size:24px;scrollbar-width:none");
  context.layout();
  CHECK(body.bounds().width == 168);
  CHECK(body.measuredWidth == 168);
  CHECK(root.scrollLimit() == (Vec2{0,122}));
  REQUIRE(root.scrollTo({0,0}));
  REQUIRE(context.dispatchEvent(Input{Action::Wheel, {20,20}, 0, false, {}, {0,20}}));
  CHECK(root.scrollOffset().y == 20);

  root.setCss("padding:16px;overflow-x:hidden;overflow-y:auto;scrollbar-size:auto");
  context.layout();
  CHECK(body.measuredWidth == 156);
  CHECK(body.bounds().width == 156);
  root.setCss("padding:16px;overflow-y:auto;scrollbar-width:thin;scrollbar-size:20px");
  context.layout();
  CHECK(body.bounds().width == 148);

  context.resize({400,500});
  context.layout();
  CHECK(body.measuredWidth == 368);
  CHECK(body.bounds().width == 368);
  CHECK(root.scrollLimit() == (Vec2{0,0}));
  CHECK(root.scrollOffset() == (Vec2{0,0}));
  CHECK_THROWS_AS(root.setCss("scrollbar-size:-1px"), std::invalid_argument);
  CHECK_THROWS_AS(root.setCss("scrollbar-size:0px"), std::invalid_argument);
  CHECK_THROWS_AS(root.setCss("scrollbar-size:12em"), std::invalid_argument);
}

TEST_CASE("Root automatic gutters account for overflow induced on the other axis") {
  Context context;
  context.resize({100,100});
  auto& root = context.createElement<Panel>();
  root.setCss("overflow:auto;scrollbar-size:20px");
  auto& body = root.createElement<Element>();
  body.setCss("width:90px;height:200px");
  context.layout();
  CHECK(root.scrollLimit() == (Vec2{10,120}));
  context.resize({120,100});
  context.layout();
  CHECK(root.scrollLimit() == (Vec2{0,100}));
  context.resize({120,220});
  context.layout();
  CHECK(root.scrollLimit() == (Vec2{0,0}));
}

TEST_CASE("Nested custom scrollbar sizes remain overlays without reserving root gutters") {
  Context context;
  context.resize({200,200});
  auto& root = context.createElement<Panel>();
  auto& nested = root.createElement<Panel>();
  nested.setCss("width:100px;height:100px;overflow-y:auto;scrollbar-size:20px");
  auto& content = nested.createElement<Element>();
  content.setCss("height:400px");
  content.setFocusable(false);
  context.layout();
  CHECK(content.bounds().width == 100);
  CHECK(root.scrollLimit() == (Vec2{0,0}));
  click(context, {82,95});
  CHECK(nested.scrollOffset().y == 100);
}

TEST_CASE("Text input kinds validate ISO civil values and permit editing drafts") {
  using namespace ladybyte::ui;
  CHECK(validInputValue(InputKind::Date, "2024-02-29"));
  CHECK_FALSE(validInputValue(InputKind::Date, "2023-02-29"));
  CHECK_FALSE(validInputValue(InputKind::Date, "0000-01-01"));
  CHECK(validInputValue(InputKind::Week, "2020-W53"));
  CHECK_FALSE(validInputValue(InputKind::Week, "2021-W53"));
  CHECK(validInputValue(InputKind::LocalDateTime, "2024-12-31T23:59"));
  CHECK_FALSE(validInputValue(InputKind::Time, "24:00"));
  CHECK_FALSE(validInputValue(InputKind::Month, "2024-13"));
  CHECK(validInputValue(InputKind::Email, "name+tag@localhost"));
  CHECK_FALSE(validInputValue(InputKind::Email, "name@host-.org"));
  CHECK_FALSE(validInputValue(InputKind::Url, "relative/path"));
  CHECK(validInputValue(InputKind::Telephone, "+49 (0) 1234"));
  Context context;
  auto& input = context.createElement<TextInput>();
  input.setRequired(true);
  CHECK_FALSE(input.checkValidity());
  input.setInputKind(InputKind::Date);
  CHECK_THROWS_AS(input.setValue("2023-02-29"),std::invalid_argument);
  input.setValue("2024-02-29");
  CHECK(input.checkValidity());
  input.setValidator([](std::string_view) { return false; });
  CHECK_FALSE(input.checkValidity());
  input.setValidator({});
  input.setMaxLength(3);
  CHECK_FALSE(input.checkValidity());
  input.setMaxLength(0);
  CHECK(input.checkValidity());
  CHECK_THROWS_AS(input.setPassword(true),std::invalid_argument);
  input.setValue("");
  context.resize({400, 200});
  context.layout();
  REQUIRE(context.focusManager().focusNext());
  int submitted = 0;
  auto connection = input.events.subscribe<Submitted>([&](const auto&) { ++submitted; });
  Input text{Action::Text}; text.text = "2024-"; context.dispatchEvent(text);
  CHECK(input.value() == "2024-");
  CHECK_FALSE(input.checkValidity());
  context.dispatchEvent(Input{Action::KeyDown,{},13});
  CHECK(submitted == 0);
  text.text = "02-29"; context.dispatchEvent(text);
  CHECK(input.checkValidity());
  context.dispatchEvent(Input{Action::KeyDown,{},13});
  CHECK(submitted == 1);
}

TEST_CASE("Structured option groups retain flattened indices and reject disabled user selection") {
  Context context;
  auto& root = context.createElement<Panel>();
  auto& field = root.createElement<Select>();
  field.setOptions({Option("First").value("a"), Optgroup({Option("Blocked"), Option("Disabled").disabled()}).label("Off").disabled(),
                    Optgroup({Option("Skip").disabled(), Option("Last").value("z")}).label("On")});
  CHECK(field.items() == std::vector<std::string>{"First", "Blocked", "Disabled", "Skip", "Last"});
  CHECK(field.choiceRows().rowCount() == 7);
  CHECK(field.choiceRows().rowFor(4) == 6);
  CHECK(field.choiceRows().first() == 0);
  CHECK(field.choiceRows().last() == 4);
  CHECK(field.choiceRows().advance(0, 1) == 4);
  field.setSelectedIndex(1);
  CHECK(field.selectedValue() == "Blocked");
  int changes = 0;
  auto connection = field.events.subscribe<SelectionChanged>([&](const auto&) { ++changes; });
  field.setSelectedIndex(0);
  context.resize({260,360});
  context.layout();
  REQUIRE(field.requestFocus());
  context.dispatchEvent(Input{Action::KeyDown, {}, 32});
  REQUIRE(field.isOpen());
  context.dispatchEvent(Input{Action::KeyDown, {}, 0x40000051});
  paint(context);
  context.dispatchEvent(Input{Action::KeyDown, {}, 13});
  CHECK(field.selectedIndex() == 4);
  CHECK(field.selectedValue() == "z");
  CHECK(changes == 1);
  CHECK_FALSE(field.isOpen());
  CHECK_THROWS_AS(field.setOptions({Option("Invalid").value(std::string("x\0y",3))}), std::invalid_argument);
  CHECK(field.selectedValue() == "z");
}

TEST_CASE("Datalist overlay allows free entry and uses text validation for suggestions") {
  Context context;
  auto& root = context.createElement<Panel>();
  auto& field = root.createElement<TextInput>();
  field.setSuggestions(Datalist({Option("First").value("one"), Option("Skipped").disabled(), Option("Long").value("toolong")}));
  field.setValue("custom");
  field.setMaxLength(3);
  auto& below = root.createElement<Button>("Covered");
  int changes = 0;
  auto connection = field.events.subscribe<TextChanged>([&](const auto&) { ++changes; });
  context.resize({260,360});
  context.layout();
  REQUIRE(field.requestFocus());
  const auto original = below.bounds();
  context.dispatchEvent(Input{Action::KeyDown, {}, 0x40000051});
  REQUIRE(field.suggestionsOpen());
  paint(context);
  CHECK(below.bounds().x == original.x);
  CHECK(below.bounds().y == original.y);
  context.dispatchEvent(Input{Action::KeyDown, {}, 0x40000051});
  context.dispatchEvent(Input{Action::KeyDown, {}, 13});
  CHECK(field.value() == "custom");
  CHECK(changes == 0);
  context.dispatchEvent(Input{Action::KeyDown, {}, 0x40000051});
  context.dispatchEvent(Input{Action::KeyDown, {}, 13});
  CHECK(field.value() == "one");
  CHECK(changes == 1);
  field.setPassword(true);
  context.dispatchEvent(Input{Action::KeyDown, {}, 0x40000051});
  CHECK_FALSE(field.suggestionsOpen());
  field.setPassword(false);
  field.setReadOnly(true);
  context.dispatchEvent(Input{Action::KeyDown, {}, 0x40000051});
  CHECK_FALSE(field.suggestionsOpen());
  CHECK_THROWS_AS(field.setSuggestions(Datalist({Option("bad").value("bad\nvalue")})), std::invalid_argument);
}

TEST_CASE("Declarative choices preserve retained indices when switching plain and structured sources") {
  namespace d = ui::declarative;
  Context context;
  d::ElementRef<Select> field;
  d::setContent(context, d::Select().items({"One", "Two"}).selectedIndex(1).ref(field));
  REQUIRE(field.get());
  auto* retained = field.get();
  CHECK(retained->selectedValue() == "Two");
  d::setContent(context, d::Select(d::Option("One"), d::Optgroup(d::Option("Deux").value("two")).label("Group")).selectedIndex(1).ref(field));
  REQUIRE(field.get() == retained);
  CHECK(field.get()->selectedValue() == "two");
  d::setContent(context, d::Select().items({"One", "Second"}).selectedIndex(1).ref(field));
  REQUIRE(field.get() == retained);
  CHECK(field.get()->selectedValue() == "Second");
  d::ElementRef<TextInput> input;
  d::setContent(context, d::TextInput(d::Datalist(d::Option("One"))).ref(input));
  REQUIRE(input.get());
  CHECK(input.get()->suggestions().options.size() == 1);
}
