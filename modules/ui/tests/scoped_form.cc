#include "scoped_form.h"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("LBX literal Style scopes widget root and nearest descendants") {
  using namespace ladybyte::ui;
  Context context;
  ScopedForm form;
  declarative::mount<ScopedForm>(context, form);
  context.resize({400, 300});
  context.layout();
  auto next = [&] {
    REQUIRE(context.focusManager().focusNext());
    auto* button = dynamic_cast<Button*>(context.focusManager().focused());
    REQUIRE(button);
    return button;
  };
  auto* action = next();
  REQUIRE(action->id() == "scoped_action");
  auto* player = action->parent();
  REQUIRE(player);
  REQUIRE(player->id() == "scoped_player");
  CHECK(player->style().padding.left == 16);
  CHECK(action->style().radius == 8);
  auto* inner = next();
  REQUIRE(inner->id() == "scoped_internal");
  CHECK(inner->style().radius == 3);
  auto* custom = next();
  REQUIRE(custom->id() == "scoped_custom");
  CHECK(custom->style().radius != 8);
  auto* conditional = next();
  REQUIRE(conditional->id() == "scoped_conditional");
  auto life = conditional->lifetime();
  const auto originalPadding = conditional->style().padding.left;
  form.alternate.set(true);
  context.update();
  REQUIRE_FALSE(life.expired());
  CHECK(context.focusManager().focused() == conditional);
  CHECK(conditional->style().padding.left == 23);
  form.alternate.set(false);
  context.update();
  REQUIRE_FALSE(life.expired());
  CHECK(conditional->style().padding.left == originalPadding);
  CHECK(conditional->style().radius == 8);
  auto* peer = next();
  REQUIRE(peer->id() == "scoped_peer");
  CHECK(peer->style().radius != 8);
}

TEST_CASE("LBX rich inline text uses one retained paragraph and updates without child widgets") {
  using namespace ladybyte::ui;
  Context context;
  RichInlineForm form;
  declarative::mount<RichInlineForm>(context, form);
  auto* paragraph = form.paragraph.get();
  REQUIRE(paragraph);
  REQUIRE(paragraph->richText());
  CHECK(paragraph->text() == "Hello world again!\nשלום marked");
  form.word.set("friend");
  context.update();
  CHECK(form.paragraph.get() == paragraph);
  CHECK(paragraph->text() == "Hello friend again!\nשלום marked");
  form.plain.set(true);
  context.update();
  CHECK(form.paragraph.get() == paragraph);
  CHECK(paragraph->text() == "Plain replacement");
  CHECK_FALSE(paragraph->richText());
  form.plain.set(false);
  context.update();
  CHECK(paragraph->richText().has_value());
}


TEST_CASE("LBX Ruby annotation changes without remounting its text block") {
  using namespace ladybyte::ui;
  Context context;
  RubyForm form;
  declarative::mount<RubyForm>(context, form);
  auto* paragraph = form.paragraph.get();
  REQUIRE(paragraph);
  REQUIRE(paragraph->richText());
  CHECK(paragraph->text() == "Study 漢字!");
  auto initial = *paragraph->richText();
  form.pronunciation.set("kan");
  context.update();
  CHECK(form.paragraph.get() == paragraph);
  REQUIRE(paragraph->richText());
  CHECK(*paragraph->richText() != initial);
  CHECK(paragraph->text() == "Study 漢字!");
  auto runs = paragraph->richText()->runs();
  CHECK(std::ranges::any_of(runs, [](const auto& run) {
    return run.ruby && run.ruby->annotation.front().text == "kan";
  }));
}

TEST_CASE("LBX anchor markup activates retained host event handlers") {
  using namespace ladybyte::ui;
  Context context;
  InlineLinkForm form;
  declarative::mount<InlineLinkForm>(context, form);
  context.resize({320,160}); context.layout();
  REQUIRE(context.focusManager().focusNext());
  REQUIRE(context.focusManager().focused());
  CHECK(context.focusManager().focused()->id() == "links");
  CHECK(context.dispatchEvent(Input{Action::KeyDown,{},13}));
  CHECK(context.dispatchEvent(Input{Action::KeyUp,{},13}));
  CHECK(form.chosen.get() == "/lesson");
  form.target.set("/next"); context.update();
  REQUIRE(context.focusManager().focused());
  CHECK(context.focusManager().focused()->id() == "links");
  CHECK(context.dispatchEvent(Input{Action::KeyDown,{},13}));
  CHECK(context.dispatchEvent(Input{Action::KeyUp,{},13}));
  CHECK(form.chosen.get() == "/next");
  REQUIRE(context.focusManager().focusNext());
  CHECK(context.dispatchEvent(Input{Action::KeyDown,{},13}));
  CHECK(context.dispatchEvent(Input{Action::KeyUp,{},13}));
  CHECK(form.chosen.get() == "#review");
}
