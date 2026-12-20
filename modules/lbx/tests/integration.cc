#include <catch2/catch_test_macros.hpp>

#include "view.lbxh"

TEST_CASE("Generated bindings, callbacks, references and keyed identity use the retained UI") {
  using namespace ladybyte;
  ui::Context context;
  sample::View view;

  struct Host {
      sample::View* view;

      auto render() {
        return view->render();
      }
  };

  ui::declarative::mount<Host>(context, &view);
  REQUIRE(view.label.get());
  CHECK(view.label.get()->text() == "Counter: 0");
  auto* first = view.buttons[0].get();
  REQUIRE(first);
  CHECK(first->text() == "0");
  first->clicked.publish(ui::Clicked{});
  context.update();
  CHECK(view.label.get()->text() == "Counter: 1");
  CHECK(view.renders == 1);
  view.reverse.set(true);
  context.update();
  CHECK(view.renders == 2);
  CHECK(view.buttons[0].get() == first);
  first->clicked.publish(ui::Clicked{});
  context.update();
  CHECK(view.label.get()->text() == "Counter: 2");
  ui::declarative::unmount(context);
  CHECK_FALSE(view.label.get());
  CHECK_FALSE(view.buttons[0].get());
  ui::declarative::setContent(context, sample::Badge());
}

TEST_CASE("Typed event, numeric binding and component children share native UI state") {
  using namespace ladybyte;
  using namespace ui::declarative;
  ui::Context context;
  context.setStyleSheet(".first {padding: 3px} .second {height: 20px}");
  ElementRef<ui::Label> ref;
  State<int> value{12};
  setContent(context, sample::Meter(ref, value));
  auto* label = ref.get();
  REQUIRE(label);
  CHECK(label->text() == "12");
  CHECK(label->style().padding.left == 3);
  CHECK(label->style().height == 20);
  label->events.publish(sample::Changed{});
  context.update();
  REQUIRE(ref.get() == label);
  CHECK(label->text() == "42");
}

TEST_CASE("LBX controls update through native events and distinguish both separators") {
  using namespace ladybyte;
  ui::Context context;
  ui::declarative::State<double> volume{25};
  ui::declarative::ElementRef<ui::Slider> slider;
  ui::declarative::ElementRef<ui::ProgressBar> progress;
  ui::declarative::setContent(context, sample::Controls(volume, slider, progress));
  context.resize({300, 500});
  context.layout();
  REQUIRE(slider.get());
  REQUIRE(progress.get());
  auto bounds = slider.get()->bounds();
  auto point = ui::Vec2{bounds.width / 2, bounds.y + bounds.height / 2};
  context.dispatchEvent(ui::Input{ui::Action::Down, point});
  context.dispatchEvent(ui::Input{ui::Action::Up, point});
  context.update();
  CHECK(volume.get() == 50);
  CHECK(progress.get()->value() == 50);
}
