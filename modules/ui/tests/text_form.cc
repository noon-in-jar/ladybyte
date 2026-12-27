#include "text_form.h"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("Shared LBX text form binds committed edits in both directions") {
  using namespace ladybyte::ui;
  Context context;
  TextForm form;
  declarative::setContent(context, declarative::Component<TextForm>(form));
  context.resize({400, 400});
  context.layout();
  REQUIRE(context.focusManager().focusNext());
  auto* input = dynamic_cast<TextInput*>(context.focusManager().focused());
  REQUIRE(input);
  REQUIRE(input->id() == "username");
  auto type = [&](std::string value, Action action = Action::Text) {
    Input event{action};
    event.text = std::move(value);
    context.dispatchEvent(event);
    context.update();
  };
  type("👩‍💻", Action::Composition);
  CHECK(form.username.get().empty());
  type("👩‍💻");
  type("e\xcc\x81");
  type("!");
  CHECK(form.username.get() == "👩‍💻e\xcc\x81");
  type("a");
  type("z");
  CHECK(form.username.get() == "👩‍💻e\xcc\x81" "a");
  CHECK(form.edits.get() == 3);
  form.username.set("Reset");
  context.update();
  CHECK(input->value() == "Reset");
  CHECK(form.edits.get() == 3);
  form.readOnly.set(true);
  context.update();
  type("!");
  CHECK(input->value() == "Reset");
  context.dispatchEvent(Input{Action::KeyDown, {}, 13});
  CHECK(form.submissions.get() == 1);
  REQUIRE(context.focusManager().focusNext());
  auto* notes = dynamic_cast<TextArea*>(context.focusManager().focused());
  REQUIRE(notes);
  context.dispatchEvent(Input{Action::KeyDown, {}, 13});
  context.dispatchEvent(Input{Action::KeyDown, {}, 9});
  context.update();
  CHECK(form.notes.get() == "Line\n\t");
  context.dispatchEvent(Input{Action::KeyDown, {}, 13, false, {.ctrl = true}});
  CHECK(form.submissions.get() == 2);
  REQUIRE(context.focusManager().focusNext()); // password
  REQUIRE(context.focusManager().focusNext()); // static value
  auto* staticInput = dynamic_cast<TextInput*>(context.focusManager().focused());
  REQUIRE(staticInput);
  REQUIRE(staticInput->id() == "static_value");
  REQUIRE(staticInput->value() == "Fixed");
  type("X");
  REQUIRE(staticInput->value() == "FixedX");
  form.enabled.set(false);
  context.update();
  CHECK(staticInput->value() == "FixedX");
}

TEST_CASE("Typed LBX editors reuse native pickers and editor") {
  using namespace ladybyte::ui;
  Context context;
  declarative::setContent(context, declarative::Component<TypedInputForm>());
  context.resize({400,400});
  context.layout();
  REQUIRE(context.focusManager().focusNext());
  auto* email = dynamic_cast<TextInput*>(context.focusManager().focused());
  REQUIRE(email);
  CHECK(email->inputKind() == InputKind::Email);
  CHECK(email->required());
  CHECK(email->checkValidity());
  REQUIRE(context.focusManager().focusNext());
  auto* date = dynamic_cast<TextInput*>(context.focusManager().focused());
  REQUIRE(date);
  CHECK(date->inputKind() == InputKind::Date);
  CHECK(date->checkValidity());
  REQUIRE(context.focusManager().focusNext());
  auto* picker = dynamic_cast<DatePicker*>(context.focusManager().focused());
  REQUIRE(picker);
  CHECK(picker->value() == std::chrono::year{2025}/std::chrono::May/3);
  REQUIRE(context.focusManager().focusNext());
  auto* swatch = dynamic_cast<ColorPicker*>(context.focusManager().focused());
  REQUIRE(swatch);
  CHECK(swatch->value() == Color{12,34,56,255});
}
