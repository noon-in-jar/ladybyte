#include "selection_form.h"
#include <ladybyte/ui.h>
#include <emscripten.h>

namespace {
  using namespace ladybyte::ui;
  SelectionForm form;
  Context imperative;
  ComboBox* combo{};
  Select* select{};
  ladybyte::core::EventConnection change;
  int imperativeChanges{};
}
extern "C" {
  EMSCRIPTEN_KEEPALIVE void selection_restart() {
    change = {};
    imperative.setRoot({});
    form = SelectionForm{};
    declarative::setContent(declarative::Component<SelectionForm>(form));
  }
  EMSCRIPTEN_KEEPALIVE void selection_set(int index) { form.selected.set(index); declarative::update(); }
  EMSCRIPTEN_KEEPALIVE void selection_reduce(int value) { form.reduced.set(value); declarative::update(); }
  EMSCRIPTEN_KEEPALIVE void selection_enable(int value) { form.enabled.set(value); declarative::update(); }
  EMSCRIPTEN_KEEPALIVE void selection_widen() { form.wide.set(true); declarative::update(); }
  EMSCRIPTEN_KEEPALIVE void selection_imperative() {
    declarative::unmount();
    auto& p = imperative.createElement<Panel>();
    combo = &p.createElement<ComboBox>(std::vector<std::string>{"One","Two","Three"});
    combo->setId("imperative_combo");
    combo->setSelectedIndex(1);
    select = &p.createElement<Select>(std::vector<std::string>{"Mono","Stereo"});
    select->setId("imperative_select");
    imperativeChanges = 0;
    change = combo->events.subscribe<SelectionChanged>([](const auto&) { ++imperativeChanges; });
  }
  EMSCRIPTEN_KEEPALIVE int selection_validate() {
    int rejected = 0;
    try { combo->setSelectedIndex(3); } catch (const std::out_of_range&) { ++rejected; }
    try { combo->setItems({std::string("x\0y",3)}); } catch (const std::invalid_argument&) { ++rejected; }
    try { combo->setItems({"\xff"}); } catch (const std::invalid_argument&) { ++rejected; }
    return combo->selectedIndex()==1 && combo->items().size()==3 ? rejected : 0;
  }
  EMSCRIPTEN_KEEPALIVE void selection_imperative_reduce() {
    combo->setItems({"One"}); combo->setText("Non-option caption");
  }
  EMSCRIPTEN_KEEPALIVE int selection_imperative_index() { return combo->selectedIndex(); }
  EMSCRIPTEN_KEEPALIVE int selection_imperative_changes() { return imperativeChanges; }
}
int main() { selection_restart(); }
