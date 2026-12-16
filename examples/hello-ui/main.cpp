#include <ladybyte/ui.h>

#include <chrono>
#include <iostream>
#include <string_view>
#include <thread>
using namespace ladybyte;

int main(int argc, char** argv) {
	using namespace std::chrono_literals;
	const bool smoke = argc > 1 && std::string_view(argv[1]) == "--smoke";
	app::WindowConfig config{.title = "Hello LadyByte", .width = 480, .height = 320};
	if (smoke && argc > 2) {
		const std::string_view backend = argv[2];
		if (backend == "headless") {
			config.backend = app::WindowBackend::Headless;
		} else if (backend == "x11") {
			config.backend = app::WindowBackend::X11;
		} else if (backend == "wayland") {
			config.backend = app::WindowBackend::Wayland;
		} else {
			std::cerr << "Unknown smoke backend: " << backend << '\n';
			return 1;
		}
	}
	ladybyte::platform::Context platform;
	app::Application application{platform};
	if (!application.start()) {
		return 1;
	}
	auto id = application.open(config);
	if (!id || !ui::FontManager::add(LB_FONT) || !ui::FontManager::add(LB_ARABIC_FONT)) {
		return 2;
	}

	auto stack = std::make_shared<ui::Stack>();
	stack->setBox({.padding = {36, 32, 36, 32}});
	stack->spacing = 20;
	auto title = std::make_shared<ui::Label>("سلام به Ladybytes.");
	title->style = {{"Lato, Noto Naskh Arabic", 28, 700}, {.1, .12, .28}, ui::Alignment::center};
	stack->add(title);
	ui::Image icon(100, 100);
	ui::Painter p(icon);
	p.fill(ui::Path{}.ellipse({2, 2, 96, 96}),
	       ui::Brush({.35, .2, .9}, {{0, 0}, {95, 100}, {.1, .7, .8}}));
	p.stroke(ui::Path{}.move({28, 50}).line({45, 67}).line({75, 33}), {ui::Color{1, 1, 1}, 7});
	stack->add(std::make_shared<ui::ImageView>(icon));
	auto button = std::make_shared<ui::Button>("Say hello");
	button->style.font = {"Lato", 18};
	button->clicked = [title, count = 0]() mutable {
		title->setText("Hello " + std::to_string(++count) + "!");
	};
	stack->add(button);
	auto view = ui::View::attach(application, id, stack);
	if (!view) {
		return 3;
	}
	auto close = application.events().subscribe<app::WindowDestroyed>([&](auto&) {
		application.publisher()->publish({app::ApplicationQuitRequested{}});
	});
	if (smoke) {
		const auto deadline = std::chrono::steady_clock::now() + 3s;
		do {
			if (!application.frame()) {
				return 4;
			}
			if (view->frames() && view->result() == app::Presentation::presented) {
				return 0;
			}
			std::this_thread::sleep_for(10ms);
		} while (std::chrono::steady_clock::now() < deadline);
		std::cerr << "UI presentation timed out (status " << static_cast<int>(view->result())
		          << ")\n";
		return 5;
	}
	return application.run(app::Execution::eventDriven) ? 0 : 6;
}
