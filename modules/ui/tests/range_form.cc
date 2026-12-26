#include "range_form.h"

#include <catch2/catch_test_macros.hpp>
#include <limits>

TEST_CASE("Shared LBX toolbar and range form preserves silent model updates") {
  using namespace ladybyte::ui;
  Context context;
  RangeForm form;
  declarative::setContent(context, declarative::Component<RangeForm>(form));
  context.resize({500, 60});
  context.layout();
  REQUIRE(context.focusManager().focusNext());
  auto* slider = dynamic_cast<Slider*>(context.focusManager().focused());
  REQUIRE(slider);
  REQUIRE(slider->id() == "range_level");
  REQUIRE(dynamic_cast<Toolbar*>(slider->parent()));
  CHECK(slider->range() == Range{10,110,5});
  CHECK(slider->value() == 35);
  context.dispatchEvent(Input{Action::KeyDown, {}, 0x4000004f}); // Right
  context.update();
  CHECK(form.level.get() == 40);
  CHECK(form.edits.get() == 1);
  form.level.set(65);
  context.update();
  CHECK(slider->value() == 65);
  CHECK(form.edits.get() == 1);
  form.enabled.set(false);
  context.update();
  CHECK(slider->state().disabled);
}

TEST_CASE("Imperative toolbar owns slider and progress model with consistent range validation") {
  using namespace ladybyte::ui;
  Context context;
  auto& bar = context.createElement<Toolbar>();
  auto& slider = bar.createElement<Slider>();
  auto& progress = bar.createElement<ProgressBar>();
  slider.setRange(-10,90,5);
  progress.setRange(slider.range());
  int edits = 0;
  auto conn = slider.events.subscribe<ValueChanged>([&](const auto& event) {
    ++edits;
    progress.setValue(event.value);
  });
  slider.setValue(100);
  CHECK(slider.value() == 90);
  CHECK(edits == 0);
  slider.setRange(0,20,2);
  CHECK(slider.value() == 20);
  CHECK(edits == 0);
  CHECK_THROWS_AS(slider.setRange(2,2), std::invalid_argument);
  CHECK_THROWS_AS(slider.setValue(std::numeric_limits<double>::infinity()), std::invalid_argument);
  context.resize({350, 50});
  context.layout();
  REQUIRE(slider.requestFocus());
  context.dispatchEvent(Input{Action::KeyDown, {}, 0x40000050});
  CHECK(slider.value() == 18);
  CHECK(progress.value() == 18);
  CHECK(edits == 1);
}

TEST_CASE("Shared LBX SpinBox commits finite decimals and relative steps") {
  using namespace ladybyte::ui;
  Context context;
  RangeForm form;
  form.includeSlider.set(false);
  declarative::setContent(context, declarative::Component<RangeForm>(form));
  context.resize({800, 70});
  context.layout();
  REQUIRE(context.focusManager().focusNext());
  auto* spin = dynamic_cast<SpinBox*>(context.focusManager().focused());
  REQUIRE(spin);
  CHECK(spin->id() == "range_spin");
  CHECK(spin->value() == 2.5);
  for (auto key : {std::uint32_t('3'), std::uint32_t('.'), std::uint32_t('3'), 13u})
    context.dispatchEvent(Input{Action::KeyDown, {}, key});
  context.update();
  CHECK(form.quantity.get() == 3.3);
  CHECK(form.spinEdits.get() == 1);
  context.dispatchEvent(Input{Action::KeyDown, {}, 0x40000052}); // Up
  context.update();
  CHECK(form.quantity.get() == 3.8);
  CHECK(form.spinEdits.get() == 2);
  form.quantity.set(-100);
  context.update();
  CHECK(spin->value() == -10);
  CHECK(form.spinEdits.get() == 2);
}
