#include "imperative_view.h"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("Shared imperative view creates, updates, reorders and replaces widgets") {
  using namespace ladybyte::ui;
  Context context;
  ImperativeView view(context);
  REQUIRE(view.button->parent() == &view.panel);
  REQUIRE(view.label.parent() == &view.panel);
  REQUIRE(view.label.text() == "0");
  REQUIRE_THROWS_AS(context.createElement<Panel>(), std::logic_error);
  context.resize({400, 160});
  context.layout();
  REQUIRE(view.label.bounds().width >= 32);
  REQUIRE(view.button->requestFocus());
  context.dispatchEvent(Input{Action::KeyDown, {}, 13});
  context.dispatchEvent(Input{Action::KeyUp, {}, 13});
  REQUIRE(view.label.text() == "1");
  REQUIRE(view.protectedDuringDispatch);
  REQUIRE(view.replaceButton());
  REQUIRE(view.button->parent() == &view.panel);
  context.layout();
  REQUIRE(view.button->bounds().x < view.label.bounds().x);
  REQUIRE(view.button->requestFocus());
  context.dispatchEvent(Input{Action::KeyDown, {}, 13});
  context.dispatchEvent(Input{Action::KeyUp, {}, 13});
  REQUIRE(view.label.text() == "2");
  auto root = view.panel.lifetime();
  auto button = view.button->lifetime();
  context.setRoot({});
  REQUIRE(root.expired());
  REQUIRE(button.expired());
}
