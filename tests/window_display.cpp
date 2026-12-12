#include <ladybyte/app/window.h>
#include <string_view>

using namespace ladybyte::app;

int main(int argc, char **argv) {
	WindowConfig config;
	config.title = "LadyByte test";
	if (argc > 1) {
		const std::string_view name = argv[1];
		if (name == "wayland")
			config.backend = WindowBackend::Wayland;
		else if (name == "x11")
			config.backend = WindowBackend::X11;
		else
			return 1;
	}

	Window window;
	for (int i = 0; i < 2; ++i) {
		if (!window.open(config) || !window.poll() || window.open(config))
			return 2;
		if (window.backend() == WindowBackend::Automatic)
			return 3;
		if (config.backend != WindowBackend::Automatic &&
			window.backend() != config.backend)
			return 4;
		window.close();
		if (window.poll())
			return 5;
	}
}
