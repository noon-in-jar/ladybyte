#include <ladybyte/platform/execution.h>
#include <string_view>
#include <vector>

#ifndef __EMSCRIPTEN__
#include <array>
#include <thread>
#endif

using namespace ladybyte::platform;

#ifndef __EMSCRIPTEN__
static bool waitForPublication(Context &platform, const WindowConfig &config) {
	using namespace std::chrono_literals;

	EventQueue events;
	Window window{platform};
	if (!window.open(config, events, 1))
		return false;
	if (!window.features().blockingWait)
		return true;

	EventWaiter waiter(platform, events);
	if (!waiter || !window.poll())
		return false;
	events.clear();

	const std::array windows{&window};
	std::jthread producer([&] {
		std::this_thread::sleep_for(50ms);
		events.publish({KeyPressed{44}, {1, 0, true}});
	});

	const auto deadline = eventTime() + 2s;
	while (true) {
		const auto remaining = deadline - eventTime();
		if (remaining <= Nanoseconds::zero() || !waiter.wait(remaining, windows) ||
			!window.poll() || eventTime() >= deadline)
			return false;
		for (const auto &event : events.take())
			if (event.metadata.synthetic && event.is<KeyPressed>())
				return true;
	}
}
#endif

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
	Context platform;
	Window window{platform};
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
#ifndef __EMSCRIPTEN__
	if (!waitForPublication(platform, config))
		return 9;
#endif
}
