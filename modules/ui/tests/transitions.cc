#include <ladybyte/ui.h>

#include <catch2/catch_test_macros.hpp>
using namespace ladybyte;
using namespace std::chrono_literals;

namespace {
  using Time = ui::Context::AnimationClock::time_point;

  void paint(ui::Context& tree) {
    graphics::DisplayList list;
    graphics::Canvas canvas(list);
    tree.paint(canvas);
  }
}  // namespace

TEST_CASE("Color transitions repaint on demand and retarget from the current sample") {
  ui::Context tree;
  tree.resize({100, 100});
  tree.setStyleSheet("panel {transition-duration: 1s; transition-timing-function:linear; "
                     "transition-property:background-color}");
  auto& panel = tree.createElement<ui::Panel>();
  panel.setBackground({0, 0, 0});
  paint(tree);
  CHECK(tree.animationDeadline() == Time::max());
  panel.setBackground({200, 0, 0});
  paint(tree);
  CHECK(tree.animationDeadline() == Time{} + 16ms);
  tree.advanceAnimations(Time{} + 10ms);
  CHECK_FALSE(tree.needsRedraw());
  tree.advanceAnimations(Time{} + 500ms);
  CHECK(tree.needsRedraw());
  CHECK_FALSE(tree.needsLayout());
  CHECK(panel.style().background.red == 100);
  panel.setBackground({220, 0, 0});
  CHECK(panel.style().background.red == 100);
  panel.setBackground({0, 0, 0});
  paint(tree);
  tree.advanceAnimations(Time{} + 1s);
  CHECK(panel.style().background.red == 50);
  tree.advanceAnimations(Time{} + 900ms);
  CHECK(panel.style().background.red == 50);
  tree.advanceAnimations(Time{} + 1500ms);
  paint(tree);
  CHECK(panel.style().background.red == 0);
  CHECK(tree.animationDeadline() == Time::max());
  tree.advanceAnimations(Time{} + 2s);
  CHECK_FALSE(tree.needsRedraw());
}

TEST_CASE("Delay, discrete changes, layout, cancellation and detachment") {
  ui::Context tree;
  tree.resize({100, 100});
  tree.setStyleSheet("panel {transition-delay: 250ms; transition-duration: 1s; "
                     "transition-timing-function:steps(2,start)}");
  auto& panel = tree.createElement<ui::Panel>();
  panel.setCss("padding:0");
  paint(tree);
  panel.setCss("padding:20px; overflow:auto");
  paint(tree);
  CHECK(panel.style().scrollable);
  CHECK(panel.style().padding.top == 0);
  CHECK(tree.animationDeadline() == Time{} + 250ms);
  tree.advanceAnimations(Time{} + 250ms);
  CHECK(tree.needsLayout());
  paint(tree);
  CHECK(panel.style().padding.top == 10);
  CHECK_THROWS_AS(panel.setCss("transition-duration:-1s"), std::invalid_argument);
  CHECK_THROWS_AS(panel.setCss("transition-delay:10"), std::invalid_argument);
  CHECK_THROWS_AS(panel.setCss("transition-timing-function:steps(1,jump-none)"),
    std::invalid_argument);
  CHECK(panel.style().padding.top == 10);
  panel.setCss("padding:20px;transition-property:none");
  paint(tree);
  CHECK(panel.style().padding.top == 20);
  CHECK(tree.animationDeadline() == Time::max());
  panel.setCss("padding:20px");
  paint(tree);
  panel.setCss("padding:0");
  paint(tree);
  CHECK(tree.animationDeadline() != Time::max());
  tree.setRoot(nullptr);
  CHECK(tree.animationDeadline() == Time::max());
}

TEST_CASE("Negative delay and independent length targets") {
  ui::Context tree;
  auto& e = tree.createElement<ui::Panel>();
  tree.setStyleSheet(
    "panel{transition-duration:1s;transition-delay:-250ms;transition-timing-function:linear}");
  e.setCss("width:20px;height:40px");
  CHECK(e.style().width == 20);
  e.setCss("width:100px;height:40px;gap:8px");
  CHECK(e.style().width == 40);
  CHECK(e.style().gap == 8);
  tree.advanceAnimations(Time{} + 250ms);
  e.setCss("width:100px;height:80px");
  CHECK(e.style().width == 60);
  CHECK(e.style().height == 50);
  tree.advanceAnimations(Time{} + 750ms);
  CHECK(e.style().width == 100);
  CHECK(e.style().height == 70);
  e.setCss("transition-duration:0s;height:10px");
  CHECK(e.style().height == 10);
  CHECK(tree.animationDeadline() == Time::max());
}

TEST_CASE("Direct easing agrees with the resolved UI sample and preserves overshoot") {
  ui::Context tree;
  tree.setStyleSheet("panel { border-radius: 0; transition-property: border-radius;"
                     "transition-duration: 300ms; transition-timing-function: ease-in-out; }");
  auto& panel = tree.createElement<ui::Panel>();
  CHECK(panel.style().radius == 0);
  panel.setCss("border-radius: 12px");
  CHECK(panel.style().radius == 0);
  tree.advanceAnimations(Time{} + 150ms);
  auto weight = animation::Easing::easeInOut()(animation::progress(150ms, 300ms));
  CHECK(panel.style().radius == animation::interpolate(0, 12, weight));
  tree.advanceAnimations(Time{} + 300ms);
  panel.setCss("border-radius: 24px; transition-timing-function: cubic-bezier(0, 2, 1, 2)");
  CHECK(panel.style().radius == 12);
  tree.advanceAnimations(Time{} + 450ms);
  CHECK(panel.style().radius > 24);
  tree.advanceAnimations(Time{} + 600ms);
  CHECK(panel.style().radius == 24);
  CHECK(tree.animationDeadline() == Time::max());
}
