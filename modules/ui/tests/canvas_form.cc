#include "canvas_form.h"
#include <catch2/catch_test_macros.hpp>
#include <ranges>

TEST_CASE("Shared LBX Canvas records its content and routes pointer input", "[canvas]") {
  using namespace ladybyte;
  ui::Context context;
  int presses{},keys{};
  ui::declarative::ElementRef<ui::Canvas> canvas;
  ui::declarative::setContent(context,ui::declarative::Panel(canvas_form::drawForm(presses,&keys).ref(canvas),ui::declarative::Button("Next")));
  context.resize({240,120});context.layout();
  REQUIRE(canvas.get());
  graphics::DisplayList list;graphics::Canvas recorder(list);context.paint(recorder);
  CHECK(std::ranges::any_of(list.commands(),[](const auto& c){
    auto rect=std::get_if<graphics::DrawRect>(&c);return rect&&rect->paint.color==graphics::Color{80,100,120};
  }));
  auto origin=canvas.get()->localToGlobal({3,4});
  CHECK(canvas.get()->globalToLocal(origin)==ui::Vec2{3,4});
  context.dispatchEvent(ui::Input{ui::Action::Down,origin});
  CHECK(presses==1);
  context.dispatchEvent(ui::Input{ui::Action::Up,origin});
  CHECK(context.focusManager().focused()==canvas.get());
  context.dispatchEvent(ui::Input{ui::Action::KeyDown,{},1073741903u});
  context.dispatchEvent(ui::Input{ui::Action::KeyDown,{},1073741903u});
  CHECK(keys==2);CHECK(context.focusManager().focused()==canvas.get());
  ui::declarative::unmount(context);
}
