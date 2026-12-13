#include <ladybyte/ui.h>
using namespace ladybyte;

int main(int argc, char **argv) {
	app::Application application;
	if (!application.start())
		return 1;
	auto id = application.open(
		{.title = "Hello LadyByte", .width = 480, .height = 320});
	if (!id || !ui::FontManager::add(LB_FONT))
		return 2;

	auto stack = std::make_shared<ui::Stack>();
	stack->setBox({.padding = {36, 32, 36, 32}});
	stack->spacing = 20;
	auto title	   = std::make_shared<ui::Label>("سلام به Ladybytes.");
	title->style   = {{"Lato", 28, 700}, {.1, .12, .28}, ui::Alignment::center};
	stack->add(title);
	ui::Image	icon(100, 100);
	ui::Painter p(icon);
	p.fill(ui::Path{}.ellipse({2, 2, 96, 96}),
		   ui::Brush({.35, .2, .9}, {{0, 0}, {95, 100}, {.1, .7, .8}}));
	p.stroke(ui::Path{}.move({28, 50}).line({45, 67}).line({75, 33}),
			 {ui::Color{1, 1, 1}, 7});
	stack->add(std::make_shared<ui::ImageView>(icon));
	auto button		   = std::make_shared<ui::Button>("Say hello");
	button->style.font = {"Lato", 18};
	button->clicked	   = [title, count = 0]() mutable {
		title->setText("Hello " + std::to_string(++count) + "!");
	};
	stack->add(button);
	auto view = ui::View::attach(application, id, stack);
	if (!view)
		return 3;
	auto close =
		application.events().subscribe<core::WindowDestroyed>([&](auto &) {
			application.publisher()->publish(
				{core::ApplicationQuitRequested{}});
		});
	if (argc > 1 && std::string_view(argv[1]) == "--smoke") {
		for (int i = 0; i < 3; i++)
			if (!application.frame())
				return 4;
		return view->result() == app::Presentation::presented ? 0 : 5;
	}
	return application.run(app::Execution::eventDriven) ? 0 : 6;
}
