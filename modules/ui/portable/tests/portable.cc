#include <ladybyte/ui.h>
#include <ladybyte/ui/declarative.h>

#include "../bridge.h"
#include "basic_form.h"
#include "toggle_form.h"
#include "text_form.h"

#include <algorithm>
#include <iostream>
#include <map>
#include <stdexcept>
#include <vector>

using namespace ladybyte::ui;

namespace {
  struct View {
      Type type;
      std::map<std::string,std::string> strings;
      std::map<std::string,double> numbers;
      int parent{}, index{};
      bool visible = true, enabled = true;
      std::string editorText, committed;
      bool composing{};
  };
  std::map<int,View> views;
  int serial = 0;
  std::string error;

  void assertView(bool result, const char* expression, int line) {
    if (!result) throw std::runtime_error(std::string(expression) + " at " + std::to_string(line));
  }
#define CHECK(x) assertView(bool(x), #x, __LINE__)

  int named(std::string_view value) {
    for (const auto& [id, v] : views) {
      auto found = v.strings.find("id");
      if (found != v.strings.end() && found->second == value) return id;
    }
    throw std::runtime_error("Widget missing: " + std::string(value));
  }

  template<class F>
  bool throws(F&& operation) {
    try { operation(); return false; }
    catch (const std::exception&) { return true; }
  }
}

namespace ladybyte::ui::portable_detail {
  int createWidget(Type type) {
    // Match the supported UIKit projection; other portable widgets fail clearly.
    if (type != Type::Element && type != Type::Panel && type != Type::Label
        && type != Type::Button && type != Type::Image && type != Type::Toolbar
        && type != Type::CheckBox && type != Type::RadioButton && type != Type::Switch
        && type != Type::TextInput && type != Type::TextArea)
      throw std::invalid_argument("Unsupported test UIKit widget");
    const int id = ++serial;
    views.emplace(id, View{type});
    return id;
  }

  void removeWidget(int id) noexcept { views.erase(id); }

  void apply(int id, const char* name, const std::string& data, double number) {
    std::string_view op(name);
    if (!id) {
      if (op == "reset") { views.clear(); error.clear(); }
      else if (op == "error") { views.clear(); error = data; }
      return;
    }
    auto& view = views.at(id);
    if (op == "place") {
      const auto parent = std::stoi(data);
      if (parent) CHECK(views.at(parent).type == Type::Panel || views.at(parent).type == Type::Toolbar);
      view.parent = parent;
      view.index = int(number);
    } else if (op == "checked") {
      CHECK(view.type == Type::CheckBox || view.type == Type::RadioButton || view.type == Type::Switch);
      CHECK(number == 0 || number == 1);
      view.numbers[name] = number;
    } else if (op == "textValue" || op == "syncTextValue" || op == "restoreTextValue" || op == "cancelComposition") {
      CHECK(view.type == Type::TextInput || view.type == Type::TextArea);
      if (op == "syncTextValue" && view.composing) return;
      view.committed = view.editorText = data;
      if (op != "syncTextValue") view.composing = false;
      view.strings[name] = data;
    } else if (op == "visible") view.visible = bool(number);
    else if (op == "enabled") view.enabled = bool(number);
    else { view.strings[name] = data; view.numbers[name] = number; }
  }

  bool interactive(int id) {
    while (id) {
      auto v = views.find(id);
      if (v == views.end() || !v->second.enabled || !v->second.visible) return false;
      id = v->second.parent;
    }
    return true;
  }
  bool hasImage(const std::string& uri) { return uri == "app://images/cover.png"; }
  bool selectOpen(int) { throw std::logic_error("Unsupported"); }
  std::string readText(int id) { return views.at(id).editorText; }
  // This projection only exercises ASCII validation. Real Unicode grapheme
  // segmentation is performed by UIKit or the browser, not this test double.
  std::size_t countGraphemes(std::string_view value) {
    if (value.contains('\0')) throw std::invalid_argument("Invalid text");
    return value.size();
  }
}

namespace {
  void imperative() {
    std::weak_ptr<void> life;
    {
      Context context;
      auto& root = context.createElement<Panel>(Orientation::Horizontal, 12);
      root.setId("root");
      auto& label = root.createElement<Label>("Ready");
      label.setId("label");
      auto& button = root.createElement<Button>("Go");
      button.setId("go");
      auto& image = root.createElement<Image>();
      image.setId("image");
      image.setSource("app://images/cover.png");
      image.setAlt("Art");
      image.setFit(ImageFit::Cover);
      life = button.lifetime();
      const int rid = named("root"), bid = named("go"), iid = named("image");
      CHECK(views.at(rid).numbers.at("spacing") == 12);
      CHECK(views.at(rid).numbers.at("orientation") == int(Orientation::Horizontal));
      CHECK(views.at(iid).strings.at("source") == "app://images/cover.png");
      CHECK(views.at(iid).strings.at("alt") == "Art");
      CHECK(views.at(iid).numbers.at("imageFit") == int(ImageFit::Cover));
      int clicks = 0;
      bool guarded = false;
      auto connection = button.clicked.subscribe<Clicked>([&](const Clicked&) {
        label.setText(std::to_string(++clicks));
        guarded = throws([&] { root.remove(button); });
      });
      portable_detail::handleEvent(bid, 0, 0);
      CHECK(clicks == 1 && guarded);
      CHECK(views.at(named("label")).strings.at("text") == "1");
      root.setEnabled(false);
      portable_detail::handleEvent(bid, 0, 0);
      CHECK(clicks == 1);
      root.setEnabled(true);
      root.moveChild(button, 0);
      CHECK(named("go") == bid && views.at(bid).index == 0);
      Context other;
      CHECK(throws([&] { other.createElement<Panel>(); }));
      CHECK(throws([&] { declarative::setContent(other, declarative::Label("No")); }));
      root.remove(button);
      CHECK(!views.contains(bid) && life.expired());
    }
    CHECK(views.empty());
  }

  void declarativeRoot() {
    const auto oldSerial = serial;
    {
      Context context, other;
      BasicForm form;
      declarative::mount<BasicForm>(context, form);
      const int first = named("basic_row1"), second = named("basic_row2");
      CHECK(first > oldSerial);
      CHECK(throws([&] { declarative::setContent(other, declarative::Label("No")); }));
      CHECK(throws([&] { context.createElement<Panel>(); }));
      portable_detail::handleEvent(first, 0, 0);
      context.update();
      CHECK(views.at(named("basic_count")).strings.at("text") == "1");
      form.reverse.set(true);
      context.update();
      CHECK(named("basic_row1") == first && named("basic_row2") == second);
      CHECK(views.at(second).index == 0 && views.at(first).index == 1);
      form.mode.set(2);
      context.update();
      portable_detail::handleEvent(first, 0, 0);
      context.update();
      CHECK(views.at(named("basic_count")).strings.at("text") == "3");
      form.enabled.set(false);
      context.update();
      portable_detail::handleEvent(first, 0, 0);
      context.update();
      CHECK(views.at(named("basic_count")).strings.at("text") == "3");
      form.includeFirst.set(false);
      context.update();
      CHECK(!views.contains(first) && views.contains(second));
      declarative::unmount(other);
      CHECK(!views.empty());
      declarative::unmount(context);
      CHECK(views.empty());
      declarative::mount<BasicForm>(context, form);
      context.setRoot({});
      CHECK(views.empty());
      context.createElement<Label>("Imperative again");
    }
    CHECK(views.empty());
  }

  bool checked(int id) { return views.at(id).numbers.at("checked") != 0; }

  void imperativeToggles() {
    Context context;
    auto& toolbar = context.createElement<Toolbar>();
    toolbar.setId("toolbar");
    auto& check = toolbar.createElement<CheckBox>("Remember", false);
    check.setId("check");
    auto& power = toolbar.createElement<Switch>("Power", true);
    power.setId("power");
    auto& first = toolbar.createElement<RadioButton>("First", true);
    first.setId("first");
    auto& second = toolbar.createElement<RadioButton>("Second", false);
    second.setId("second");
    auto& subgroup = toolbar.createElement<Panel>();
    auto& independent = subgroup.createElement<RadioButton>("Independent", true);
    independent.setId("independent");
    const int tid = named("toolbar"), cid = named("check"), pid = named("power");
    const int fid = named("first"), sid = named("second"), iid = named("independent");
    CHECK(views.at(tid).type == Type::Toolbar);
    CHECK(views.at(tid).numbers.at("orientation") == int(Orientation::Horizontal));
    CHECK(views.at(tid).numbers.at("spacing") == toolbarSpacing);
    CHECK(views.at(cid).parent == tid && views.at(pid).parent == tid);
    CHECK(!checked(cid) && checked(pid) && checked(fid) && !checked(sid) && checked(iid));

    int checkEvents = 0, powerEvents = 0, radioEvents = 0, peerEvents = 0;
    auto cc = check.events.subscribe<CheckedChanged>([&](const auto& e) {
      CHECK(e.checked == check.checked()); ++checkEvents;
    });
    auto pc = power.events.subscribe<CheckedChanged>([&](const auto& e) {
      CHECK(e.checked == power.checked()); ++powerEvents;
    });
    auto sc = second.events.subscribe<CheckedChanged>([&](const auto& e) {
      CHECK(e.checked); ++radioEvents;
    });
    auto fc = first.events.subscribe<CheckedChanged>([&](const auto&) { ++peerEvents; });
    check.setChecked(true);
    power.setChecked(false);
    CHECK(checked(cid) && !checked(pid) && checkEvents == 0 && powerEvents == 0);
    portable_detail::handleEvent(cid, 0, 0);
    portable_detail::handleEvent(pid, 0, 0);
    CHECK(!checked(cid) && checked(pid) && checkEvents == 1 && powerEvents == 1);
    portable_detail::handleEvent(sid, 0, 0);
    CHECK(!checked(fid) && checked(sid) && checked(iid));
    CHECK(radioEvents == 1 && peerEvents == 0);
    portable_detail::handleEvent(sid, 0, 0);
    CHECK(radioEvents == 1);
    toolbar.setEnabled(false);
    portable_detail::handleEvent(cid, 0, 0);
    portable_detail::handleEvent(pid, 0, 0);
    CHECK(checkEvents == 1 && powerEvents == 1);
    toolbar.setEnabled(true);
    power.setVisible(false);
    portable_detail::handleEvent(pid, 0, 0);
    CHECK(powerEvents == 1);
    power.setVisible(true);
    toolbar.moveChild(second, 0);
    CHECK(named("second") == sid && views.at(sid).index == 0 && checked(sid));
    first.setGroup("other");
    first.setChecked(true);
    CHECK(checked(fid) && checked(sid));
    first.setGroup("");
    CHECK(checked(fid) && !checked(sid) && checked(iid));
    auto moved = toolbar.remove(first);
    subgroup.add(std::move(moved));
    CHECK(first.checked() && !independent.checked() && !checked(iid));
    CHECK(peerEvents == 0 && radioEvents == 1);
    portable_detail::handleEvent(fid, 0, 0); // stale projection after transfer
    CHECK(peerEvents == 0);
  }

  void declarativeToggles() {
    Context context;
    ToggleForm form;
    using namespace ladybyte::ui::declarative;
    setContent(context, declarative::Toolbar(Component<ToggleForm>(form)).id("toggle_toolbar"));
    const int bar = named("toggle_toolbar"), root = named("toggle_root");
    CHECK(views.at(bar).type == Type::Toolbar && views.at(root).parent == bar);
    const int check = named("toggle_check"), power = named("toggle_power");
    const int first = named("toggle_radio1"), second = named("toggle_radio2"), other = named("other_radio");
    CHECK(!checked(check) && checked(power) && checked(first) && !checked(second) && checked(other));
    auto activate = [&](int id) { portable_detail::handleEvent(id, 0, 0); context.update(); };
    activate(check);
    CHECK(form.check.get() && checked(check) && form.changes.get() == 1);
    form.check.set(false);
    context.update();
    CHECK(!checked(check) && form.changes.get() == 1);
    form.enabled.set(false);
    context.update();
    activate(check);
    CHECK(!checked(check) && form.changes.get() == 1);
    activate(power);
    CHECK(!form.power.get() && !checked(power) && form.changes.get() == 2);
    activate(second);
    CHECK(form.selected.get() == 2 && !checked(first) && checked(second) && checked(other));
    CHECK(form.radioChanges.get() == 1);
    activate(second);
    CHECK(form.radioChanges.get() == 1);
    form.reverse.set(true);
    context.update();
    CHECK(named("toggle_radio1") == first && named("toggle_radio2") == second);
    CHECK(views.at(second).index == 0 && checked(second));
    form.includeFirst.set(false);
    context.update();
    CHECK(!views.contains(first) && checked(second) && checked(other));
    activate(first);
    CHECK(form.radioChanges.get() == 1);
  }

  void imperativeText() {
    Context context;
    auto& root = context.createElement<Panel>();
    auto& field = root.createElement<TextInput>();
    field.setId("field");
    field.setPlaceholder("Username");
    field.setValue("A\r\nB");
    field.setMaxLength(3);
    field.setValidator([](std::string_view value) { return !value.contains('!'); });
    const auto id = named("field");
    CHECK(field.value() == "AB" && views.at(id).committed == "AB");
    CHECK(views.at(id).strings.at("placeholder") == "Username");
    int changes = 0, submits = 0;
    auto changed = field.events.subscribe<TextChanged>([&](const auto& event) {
      CHECK(event.value == field.value()); ++changes;
    });
    auto submitted = field.events.subscribe<Submitted>([&](const auto& event) {
      CHECK(event.value == field.value()); ++submits;
    });
    auto edit = [&](std::string value) {
      views.at(id).editorText = std::move(value);
      portable_detail::handleEvent(id, 4, 0);
    };
    edit("ABC");
    CHECK(field.value() == "ABC" && views.at(id).committed == "ABC" && changes == 1);
    edit("ABCD");
    CHECK(views.at(id).editorText == "ABC" && changes == 1);
    edit("A!");
    CHECK(views.at(id).editorText == "ABC" && changes == 1);
    edit(std::string("A\0B", 3));
    CHECK(views.at(id).editorText == "ABC" && changes == 1);
    field.setValue("programmatic");
    CHECK(field.value() == "programmatic" && changes == 1);
    field.select(1, 200);
    CHECK(views.at(id).strings.at("selection") == "1");
    CHECK(views.at(id).numbers.at("selection") == field.value().size());
    field.setPassword(true);
    CHECK(views.at(id).numbers.at("password") == 1);
    // Retained layout reconfiguration must not overwrite marked IME text.
    views.at(id).composing = true;
    views.at(id).editorText = "preedit";
    field.setBox(Box{});
    CHECK(views.at(id).editorText == "preedit" && changes == 1);
    field.setReadOnly(true);
    CHECK(views.at(id).editorText == "programmatic" && !views.at(id).composing);
    edit("ok");
    CHECK(field.value() == "programmatic" && views.at(id).editorText == "programmatic" && changes == 1);
    field.setReadOnly(false);
    portable_detail::handleEvent(id, 5, 0);
    CHECK(submits == 1);
    root.setEnabled(false);
    portable_detail::handleEvent(id, 5, 0);
    CHECK(submits == 1);
    root.setEnabled(true);
    auto& area = root.createElement<TextArea>();
    area.setId("area");
    area.setWrap(true);
    area.setAcceptEnter(false);
    area.setAcceptTab(true);
    area.setValue("Line\r\nNext\rLast");
    const auto aid = named("area");
    CHECK(area.value() == "Line\nNext\nLast");
    CHECK(views.at(aid).numbers.at("wrap") == 1 && views.at(aid).numbers.at("acceptTab") == 1
      && views.at(aid).numbers.at("acceptEnter") == 0);
    CHECK(throws([&] { area.setPassword(true); }));
    views.at(aid).editorText = "New\r\nLine";
    portable_detail::handleEvent(aid, 4, 0);
    CHECK(area.value() == "New\nLine" && views.at(aid).committed == "New\nLine");
  }

  void declarativeText() {
    Context context;
    TextForm form;
    declarative::mount<TextForm>(context, form);
    const int field = named("username"), notes = named("notes");
    CHECK(views.at(field).editorText.empty());
    CHECK(views.at(notes).editorText == "Line" && views.at(notes).numbers.at("wrap") == 1);
    auto edit = [&](int id, std::string value) {
      views.at(id).editorText = std::move(value);
      portable_detail::handleEvent(id, 4, 0);
      context.update();
    };
    edit(field, "Ada");
    CHECK(form.username.get() == "Ada" && form.edits.get() == 1);
    CHECK(views.at(named("value")).strings.at("text") == "Ada");
    edit(field, "Ada!");
    CHECK(form.username.get() == "Ada" && form.edits.get() == 1 && views.at(field).editorText == "Ada");
    form.username.set("Jo");
    context.update();
    CHECK(named("username") == field && views.at(field).editorText == "Jo" && form.edits.get() == 1);
    form.readOnly.set(true);
    context.update();
    edit(field, "No");
    CHECK(form.username.get() == "Jo" && views.at(field).editorText == "Jo" && form.edits.get() == 1);
    form.readOnly.set(false);
    context.update();
    edit(notes, "Line\nTwo");
    CHECK(form.notes.get() == "Line\nTwo");
    portable_detail::handleEvent(field, 5, 0);
    context.update();
    CHECK(form.submissions.get() == 1);
    form.includeField.set(false);
    context.update();
    CHECK(!views.contains(field));
    portable_detail::handleEvent(field, 5, 0);
    CHECK(form.submissions.get() == 1);
  }

  void failuresAndImages() {
    Context context;
    using namespace ladybyte::ui::declarative;
    setContent(context, declarative::Image().id("cover").source("app://images/cover.png")
      .alt("Cover").fit(ImageFit::Contain));
    CHECK(views.at(named("cover")).strings.at("alt") == "Cover");
    setContent(context, declarative::Image().source("app://missing.png"));
    CHECK(views.empty() && error.find("Unknown image") != std::string::npos);
    setContent(context, declarative::Slider());
    CHECK(views.empty() && error.find("Unsupported") != std::string::npos);
    auto& button = context.createElement<ladybyte::ui::Button>("Still works");
    button.setId("recovered");
    auto connection = button.clicked.subscribe<Clicked>([](const auto&) { throw std::runtime_error("Failure"); });
    portable_detail::handleEvent(named("recovered"), 0, 0);
    CHECK(views.empty() && error == "Failure");
    context.createElement<ladybyte::ui::Label>("Recovered");
  }
}

int main() try {
  imperative();
  declarativeRoot();
  imperativeToggles();
  declarativeToggles();
  imperativeText();
  declarativeText();
  failuresAndImages();
  CHECK(views.empty());
  std::cout << "Portable UIKit contract, C++ ownership, LBX reconciliation, images, toolbar, toggles, text and error recovery passed\n";
} catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 1;
}
