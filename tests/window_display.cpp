#include <ladybyte/platform/window.h>
#include <string_view>
#include <vector>

using namespace ladybyte::platform;

int main(int argc, char **argv) {
	WindowConfig config;
	config.title = "LadyByte test";
	WindowBackend expected = WindowBackend::Auto;
	if (argc > 1) {
		const std::string_view name = argv[1];
		if (name == "wayland")
			expected = WindowBackend::Wayland;
		else if (name == "x11")
			expected = WindowBackend::X11;
		else
			return 1;
		if (argc == 2)
			config.backend = expected;
		else if (argc != 3 || std::string_view(argv[2]) != "auto")
			return 1;
	}

	EventQueue events;
	Window window;
	for (int i = 0; i < 2; ++i) {
		if (!window.open(config, events, 1) || !window.poll() || window.open(config))
			return 2;
		if (window.backend() == WindowBackend::Automatic)
			return 3;
		if (expected != WindowBackend::Auto && window.backend() != expected)
			return 4;
		std::vector<uint32_t> pixels(config.width * config.height, 0xff204080);
		if (window.present({config.width, config.height, config.width * 4,
							std::as_bytes(std::span(pixels))}) !=
			Presentation::presented)
			return 6;
		if (!window.poll())
			return 7;
		window.close();
		if (window.poll())
			return 5;
		auto batch = events.take();
		if (batch.empty() || !batch.front().is<WindowCreated>() ||
			!batch.back().is<WindowDestroyed>())
			return 8;
	}
}
