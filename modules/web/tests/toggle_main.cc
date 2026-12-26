#include "toggle_form.h"
#include <ladybyte/ui.h>
#include <emscripten.h>

namespace {
  using namespace ladybyte::ui;
  ToggleForm form;
  Context imperative;
  RadioButton *first{}, *second{}, *other{};
  Panel* group{};
  ladybyte::core::EventConnection firstEvent, secondEvent;
  int imperativeChanges{};
}
extern "C" {
  EMSCRIPTEN_KEEPALIVE void toggle_restart() {
    firstEvent = {}; secondEvent = {};
    imperative.setRoot({});
    form = ToggleForm{};
    declarative::setContent(declarative::Component<ToggleForm>(form));
  }
  EMSCRIPTEN_KEEPALIVE void toggle_set(int value) { form.check.set(value); declarative::update(); }
  EMSCRIPTEN_KEEPALIVE void toggle_enable(int value) { form.enabled.set(value); declarative::update(); }
  EMSCRIPTEN_KEEPALIVE void toggle_reverse(int value) { form.reverse.set(value); declarative::update(); }
  EMSCRIPTEN_KEEPALIVE void toggle_include(int value) { form.includeFirst.set(value); declarative::update(); }
  EMSCRIPTEN_KEEPALIVE void toggle_select(int value) { form.selected.set(value); declarative::update(); }
  EMSCRIPTEN_KEEPALIVE void toggle_imperative() {
    declarative::unmount();
    auto detached = std::make_unique<Panel>();
    first = &detached->createElement<RadioButton>("First",true);
    first->setId("imperative_radio1");
    second = &detached->createElement<RadioButton>("Second",true);
    second->setId("imperative_radio2");
    if (first->checked() || !second->checked()) throw std::logic_error("Detached radio group");
    first->setGroup("x"); second->setGroup("x");
    first->setChecked(true);
    if (!first->checked() || second->checked()) throw std::logic_error("Detached radio selection");
    second->setChecked(true);
    auto& root = imperative.createElement<Panel>();
    other = &root.createElement<RadioButton>("Other",true);
    other->setId("imperative_other");
    other->setGroup("x");
    group = &static_cast<Panel&>(root.add(std::move(detached)));
    group->setId("imperative_group");
    imperativeChanges = 0;
    firstEvent = first->events.subscribe<CheckedChanged>([](const auto&) { ++imperativeChanges; });
    secondEvent = second->events.subscribe<CheckedChanged>([](const auto&) { ++imperativeChanges; });
  }
  EMSCRIPTEN_KEEPALIVE void toggle_move() { group->moveChild(*second,0); }
  EMSCRIPTEN_KEEPALIVE void toggle_regroup() {
    first->setGroup("else");
    first->setChecked(true);
    first->setGroup("x");
  }
  EMSCRIPTEN_KEEPALIVE int toggle_imperative_changes() { return imperativeChanges; }
}
int main() { toggle_restart(); }
