#include <ladybyte/ui.h>

#include <catch2/catch_test_macros.hpp>
using namespace ladybyte::ui;

TEST_CASE("Focus belongs to one context and never follows detached widgets") {
  Context a, b;
  auto& root = a.createElement<Panel>();
  auto& group = root.createElement<Panel>();
  auto& button = group.createElement<Button>("Press");
  auto& other = b.createElement<Button>("Other");
  REQUIRE(other.requestFocus());
  REQUIRE_FALSE(a.focusManager().requestFocus(other));
  CHECK_FALSE(root.requestFocus());
  REQUIRE(button.requestFocus());
  CHECK(group.focusWithin());
  CHECK(a.focusManager().reason() == FocusReason::Programmatic);
  button.clearFocus();
  CHECK_FALSE(root.focusWithin());
  REQUIRE(button.requestFocus());
  group.setVisible(false);
  CHECK_FALSE(button.isFocused());
  CHECK_FALSE(button.requestFocus());
  group.setVisible(true);
  REQUIRE(button.requestFocus());
  group.setEnabled(false);
  CHECK_FALSE(button.requestFocus());
  CHECK_FALSE(a.focusManager().focused());
  group.setEnabled(true);
  REQUIRE(button.requestFocus());
  auto detached = root.remove(group);
  CHECK_FALSE(button.requestFocus());
  detached.reset();
  CHECK_FALSE(a.focusManager().focusNext());
  CHECK(other.isFocused());
}

TEST_CASE("Tab sorts positive indices stably before zero and lets widgets consume it") {
  struct Editor : Element {
      bool onEvent(const Input& e) override {
        return e.action == Action::KeyDown && e.key == 9;
      }
  };

  Context c;
  auto& p = c.createElement<Panel>();
  auto& last = p.createElement<Editor>();
  last.setFocusable(true);
  p.createElement<Element>();
  auto& a = p.createElement<Button>("a");
  auto& b = p.createElement<Button>("b");
  auto& d = p.createElement<Button>("d");
  a.setTabIndex(2);
  b.setTabIndex(1);
  d.setTabIndex(1);
  p.createElement<Label>("ignore");
  p.createElement<Button>("ignore").setEnabled(false);
  p.createElement<Button>("ignore").setVisible(false);
  auto& skip = p.createElement<Button>("skip");
  skip.setTabIndex(-1);
  auto& f = c.focusManager();
  REQUIRE(c.dispatchEvent(Input{Action::KeyDown, {}, 9}));
  CHECK(b.isFocused());
  CHECK(f.focusNext());
  CHECK(d.isFocused());
  CHECK(c.dispatchEvent(Input{Action::KeyDown, {}, 9, false, {.shift = true}}));
  CHECK(b.isFocused());
  CHECK(f.focusPrevious());
  CHECK(last.isFocused());
  CHECK(c.dispatchEvent(Input{Action::KeyDown, {}, 9}));
  CHECK(last.isFocused());
  CHECK(f.focusPrevious());
  CHECK(a.isFocused());
  CHECK(skip.requestFocus());
  skip.setFocusable(false);
  CHECK_FALSE(skip.isFocused());
}

TEST_CASE("Nested scopes restore and remember without trapping ordinary scopes") {
  Context c;
  auto& p = c.createElement<Panel>();
  auto& outside = p.createElement<Button>("outside");
  REQUIRE(outside.requestFocus());
  auto& outer = p.createElement<FocusScope>();
  outer.setRestoreFocus(true);
  auto& a = outer.createElement<Button>("a");
  outer.setTrap(true);
  REQUIRE(a.isFocused());
  auto& inner = outer.createElement<FocusScope>();
  inner.setRestoreFocus(true);
  auto& b = inner.createElement<Button>("b");
  auto& d = inner.createElement<Button>("d");
  d.setAutoFocus(true);
  inner.setTrap(true);
  CHECK(d.isFocused());
  CHECK_FALSE(outside.requestFocus());
  CHECK_FALSE(a.requestFocus());
  inner.setWrap(false);
  CHECK_FALSE(c.focusManager().focusNext());
  inner.setWrap(true);
  CHECK(c.focusManager().focusNext());
  CHECK(b.isFocused());
  inner.setActive(false);
  CHECK(a.isFocused());
  inner.setActive(true);
  CHECK(b.isFocused());
  outer.remove(inner);
  CHECK(a.isFocused());
  outer.setVisible(false);
  CHECK(outside.isFocused());
  outer.setTrap(false);
  outer.setVisible(true);
  outer.setContain(true);
  CHECK(outer.enter());
  CHECK(c.focusManager().focusNext());
  CHECK(a.isFocused());
  CHECK(outside.requestFocus());
}

TEST_CASE("Overlay focus respects modality and drops removed restoration targets") {
  Context c;
  auto& p = c.createElement<Panel>();
  auto& a = p.createElement<Button>("a");
  REQUIRE(a.requestFocus());
  auto& modal = c.openOverlay(OverlayKind::Modal, {0, 0, 100, 100});
  REQUIRE(modal.createElement<Button>("close").isFocused());
  CHECK_FALSE(a.requestFocus());
  c.closeOverlay();
  CHECK(a.isFocused());
  auto& popup = c.openOverlay(OverlayKind::Popup, {0, 0, 100, 100});
  auto& b = popup.createElement<Button>("action");
  REQUIRE(b.requestFocus());
  CHECK(a.requestFocus());
  CHECK(b.requestFocus());
  p.remove(a);
  c.closeOverlay();
  CHECK_FALSE(c.focusManager().focused());
}

TEST_CASE("Typed focus events serialize requests and protect borrowed endpoints") {
  Context c;
  auto& p = c.createElement<Panel>();
  auto& a = p.createElement<Button>("a");
  auto& b = p.createElement<Button>("b");
  std::string log;
  auto one = a.events.subscribe<FocusGained>([&](const auto& e) {
    CHECK(e.next == &a);
    CHECK_THROWS_AS(p.remove(a), std::logic_error);
    b.requestFocus();
    CHECK(a.isFocused());
    log += "gain";
  });
  auto two = p.events.subscribe<FocusIn>([&](const auto&) {
    log += "in";
  });
  auto three = a.events.subscribe<FocusLost>([&](const auto& e) {
    CHECK(e.previous == &a);
    CHECK(e.next == &b);
    log += "lost";
  });
  auto four = p.events.subscribe<FocusOut>([&](const auto&) {
    log += "out";
  });
  auto five = b.events.subscribe<FocusIn>([](const auto& e) {
    e.stopPropagation();
  });
  REQUIRE(a.requestFocus());
  CHECK(log == "gaininlostout");
  CHECK(b.isFocused());
  int calls = 0;
  auto cycle = b.events.subscribe<FocusGained>([&](const auto&) {
    ++calls;
    a.requestFocus();
  });
  a.requestFocus();
  CHECK(calls > 0);
  CHECK(calls <= 32);
  CHECK(c.focusManager().focused());
}

TEST_CASE("Pointer and keyboard focus invalidate layout for CSS border geometry") {
  Context c;
  c.resize({200, 100});
  c.setStyleSheet("button:focus {color: #010203} #save:focus-visible {border-width: 4px} "
                  "panel:focus-within {background: #abcdef}");
  auto& p = c.createElement<Panel>();
  auto& a = p.createElement<Button>("Save");
  a.setId("save");
  c.dispatchEvent(Input{Action::Down, {5, 5}});
  REQUIRE(a.isFocused());
  CHECK_FALSE(a.focusVisible());
  CHECK(a.style().foreground.red == 1);
  CHECK(p.style().background.blue == 239);
  CHECK(a.style().borderWidth == 1);
  CHECK(c.focusManager().focusNext());
  CHECK(a.state().focusVisible);
  CHECK(a.style().borderWidth == 4);
  CHECK(c.needsLayout());
  c.setStyleSheet(":focus {padding: 20px}");
  c.layout();
  a.clearFocus();
  CHECK(c.needsLayout());
  CHECK_FALSE(p.state().focusWithin);
}

TEST_CASE("Focus selectors track sibling, relational and inclusive authored owners") {
  Context c;
  c.setStyleSheet("SpinBox:focus {padding:7px} SpinBox:focus-visible {border-radius:11px} "
                  "Panel:focus-within {padding:19px} SpinBox:focus + Label {padding:17px} "
                  "Panel:has(> SpinBox:focus-visible) {border-radius:23px}");
  auto& root=c.createElement<Panel>();
  auto& group=root.createElement<Panel>();
  auto& spin=group.createElement<SpinBox>();
  auto& label=group.createElement<Label>("Sibling");
  auto& other=root.createElement<Button>("Other");
  REQUIRE(c.focusManager().requestFocus(spin,FocusReason::Pointer));
  CHECK(spin.style().padding.left==7);
  CHECK(spin.style().radius!=11);
  CHECK(root.style().padding.left==19);
  CHECK(group.style().padding.left==19);
  CHECK(label.style().padding.left==17);
  REQUIRE(c.focusManager().requestFocus(spin,FocusReason::Keyboard));
  CHECK(spin.style().radius==11);
  CHECK(group.style().radius==23);
  REQUIRE(other.requestFocus());
  CHECK(spin.style().padding.left!=7);
  CHECK(group.style().padding.left!=19);
  CHECK(label.style().padding.left!=17);
  REQUIRE(spin.requestFocus());
  group.setEnabled(false);
  CHECK(spin.style().padding.left!=7);
  CHECK(group.style().padding.left!=19);
}

TEST_CASE("Spatial focus reveals the next row in a scrollable panel") {
  Context c;
  c.resize({200, 40});
  auto& p = c.createElement<Panel>();
  p.setScrollable(true);
  auto& a = p.createElement<Button>("first");
  auto& b = p.createElement<Button>("second");
  REQUIRE(a.requestFocus());
  CHECK(c.focusManager().move(FocusDirection::Down));
  c.layout();
  CHECK(b.isFocused());
  CHECK(p.scrollOffset().y > 0);
  CHECK(b.bounds().y + b.bounds().height <= 40);
}

TEST_CASE("A focus listener can defer dismissal during overlay construction") {
  Context c;
  auto& a = c.createElement<Button>("Open");
  REQUIRE(a.requestFocus());
  auto& modal = c.openOverlay(OverlayKind::Modal, {0, 0, 100, 100});
  auto close = modal.events.subscribe<FocusIn>([&](const auto&) {
    c.closeOverlay();
  });
  auto& b = modal.createElement<Button>("Cancel");
  CHECK(b.isFocused());
  c.update();
  CHECK_FALSE(c.overlay());
  CHECK(a.isFocused());
}

TEST_CASE("Throwing focus listeners release dispatch guards") {
  Context c;
  auto& a = c.createElement<Button>("Open");
  auto& modal = c.openOverlay(OverlayKind::Modal, {0, 0, 100, 100});
  auto& b = modal.createElement<Button>("Cancel");
  auto fail = b.events.subscribe<FocusLost>([](const auto&) {
    throw std::runtime_error("stop");
  });
  CHECK_THROWS_AS(c.dispatchEvent(Input{Action::KeyDown, {}, 27}), std::runtime_error);
  c.closeOverlay();
  CHECK(a.requestFocus());
}

TEST_CASE("A focus listener can disable itself and choose the next target") {
  Context c;
  auto& p = c.createElement<Panel>();
  auto& a = p.createElement<Button>("old");
  auto& b = p.createElement<Button>("new");
  auto redirect = a.events.subscribe<FocusGained>([&](const auto&) {
    a.setEnabled(false);
    CHECK(b.requestFocus());
  });
  REQUIRE(a.requestFocus());
  CHECK(b.isFocused());
  CHECK_FALSE(a.requestFocus());
}
