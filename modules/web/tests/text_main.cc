#include "text_form.h"
#include <ladybyte/ui.h>
#include <emscripten.h>

namespace {
  using namespace ladybyte::ui;
  TextForm form;
  Context imperative;
  ladybyte::core::EventConnection change;
  TextInput* input{};
  Label* output{};
}

extern "C" {
  EMSCRIPTEN_KEEPALIVE void text_restart() {
    imperative.setRoot({});
    change = {};
    form = TextForm{};
    declarative::setContent(declarative::Component<TextForm>(form));
  }
  EMSCRIPTEN_KEEPALIVE void text_reset() { form.username.set("Reset"); declarative::update(); }
  EMSCRIPTEN_KEEPALIVE void text_read_only(int value) { form.readOnly.set(value); declarative::update(); }
  EMSCRIPTEN_KEEPALIVE void text_enabled(int value) { form.enabled.set(value); declarative::update(); }
  EMSCRIPTEN_KEEPALIVE void text_include(int value) { form.includeField.set(value); declarative::update(); }
  EMSCRIPTEN_KEEPALIVE void text_imperative() {
    declarative::unmount();
    auto& panel = imperative.createElement<Panel>();
    input = &panel.createElement<TextInput>();
    input->setId("imperativeInput");
    input->setPlaceholder("Imperative");
    input->setMaxLength(2);
    input->setValidator([](std::string_view candidate) { return !candidate.contains('!'); });
    output = &panel.createElement<Label>("0");
    output->setId("imperativeValue");
    change = input->events.subscribe<TextChanged>([](const TextChanged& event) {
      output->setText(event.value);
    });
  }
  EMSCRIPTEN_KEEPALIVE void text_select() {
    // One byte into the multi-byte emoji snaps to the preceding grapheme boundary.
    input->select(1, input->value().size());
  }
}
int main() { text_restart(); }
