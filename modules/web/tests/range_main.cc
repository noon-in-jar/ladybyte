#include "range_form.h"
#include <ladybyte/ui.h>
#include <emscripten.h>

namespace {
  using namespace ladybyte::ui;
  RangeForm form;
  Context imperative;
  ladybyte::core::EventConnection change;
  Slider* slider{};
  ProgressBar* progress{};
  int edits{};
  SpinBox* spin{};
  Separator* separator{};
  int spinEdits{};
  ladybyte::core::EventConnection spinChange;
}

extern "C" {
  EMSCRIPTEN_KEEPALIVE void range_restart() {
    imperative.setRoot({});
    change = {};
    spinChange = {};
    form = RangeForm{};
    declarative::setContent(declarative::Component<RangeForm>(form));
  }
  EMSCRIPTEN_KEEPALIVE void range_set(double value) { form.level.set(value); declarative::update(); }
  EMSCRIPTEN_KEEPALIVE void range_enabled(int value) { form.enabled.set(value); declarative::update(); }
  EMSCRIPTEN_KEEPALIVE void spin_set(double value) { form.quantity.set(value); declarative::update(); }
  EMSCRIPTEN_KEEPALIVE void spin_enabled(int value) { form.spinEnabled.set(value); declarative::update(); }
  EMSCRIPTEN_KEEPALIVE void range_include(int value) { form.includeSlider.set(value); declarative::update(); }
  EMSCRIPTEN_KEEPALIVE void range_imperative() {
    declarative::unmount();
    auto& toolbar = imperative.createElement<Toolbar>();
    toolbar.setId("imperative_toolbar");
    slider = &toolbar.createElement<Slider>();
    slider->setId("imperative_slider");
    progress = &toolbar.createElement<ProgressBar>();
    progress->setId("imperative_progress");
    slider->setRange(-10,90,5);
    progress->setRange(slider->range());
    edits = 0;
    change = slider->events.subscribe<ValueChanged>([](const ValueChanged& event) {
      ++edits;
      progress->setValue(event.value);
    });
    slider->setValue(100);
    spin = &toolbar.createElement<SpinBox>();
    spin->setId("imperative_spin");
    spin->setRange(-10,10,0.5);
    spin->setValue(2.3);
    separator = &toolbar.createElement<Separator>(Orientation::Vertical);
    separator->setId("imperative_separator");
    separator->setText("Not rendered");
    spinEdits = 0;
    spinChange = spin->events.subscribe<ValueChanged>([](const auto&) { ++spinEdits; });
  }
  EMSCRIPTEN_KEEPALIVE void range_input_commit() {
    using namespace ladybyte::ui::declarative;
    declarative::State<int> inputs{0}, commits{0};
    setContent(declarative::Panel(
      declarative::Slider().id("split_slider").range({0,100,1}).value(0)
        .onInput([inputs](const ValueChanged&) { inputs.set(inputs.get() + 1); })
        .onChange([commits](const ValueChanged&) { commits.set(commits.get() + 1); }),
      declarative::Label().id("split_inputs").bindText(inputs),
      declarative::Label().id("split_commits").bindText(commits)));
  }
  EMSCRIPTEN_KEEPALIVE double spin_imperative_value() { return spin->value(); }
  EMSCRIPTEN_KEEPALIVE int spin_imperative_edits() { return spinEdits; }
  EMSCRIPTEN_KEEPALIVE void spin_imperative_set(double value) { spin->setValue(value); }
  EMSCRIPTEN_KEEPALIVE void separator_horizontal() { separator->setOrientation(Orientation::Horizontal); }
  EMSCRIPTEN_KEEPALIVE int range_imperative_edits() { return edits; }
  EMSCRIPTEN_KEEPALIVE double range_imperative_value() { return slider->value(); }
  EMSCRIPTEN_KEEPALIVE double range_imperative_progress() { return progress->value(); }
  EMSCRIPTEN_KEEPALIVE int range_imperative_validate() {
    slider->setRange(0,20,2);
    try { slider->setRange(2,2); return 0; } catch (const std::invalid_argument&) {}
    try { slider->setValue(std::numeric_limits<double>::infinity()); return 0; } catch (const std::invalid_argument&) {}
    return slider->value() == 20 && edits == 0;
  }
}
int main() { range_restart(); }
