#include <ladybyte/platform/execution.h>

#include <string_view>
#include <vector>

#ifndef __EMSCRIPTEN__
#include "test_thread.h"

#include <array>
#endif

#if defined(__linux__) && !defined(__ANDROID__)
#include <filesystem>
#include <map>

#include <sys/socket.h>
#include <sys/stat.h>
#endif

using namespace ladybyte::platform;

#ifndef __EMSCRIPTEN__
static bool waitForPublication(Context& platform, const WindowConfig& config) {
	using namespace std::chrono_literals;

	EventQueue events;
	Window window{platform};
	if (!window.open(config, events)) {
		return false;
	}
	if (!window.features().blockingWait) {
		return true;
	}

	EventWaiter waiter(platform, events);
	if (!waiter || !window.poll()) {
		return false;
	}
	events.clear();

	const std::array windows{&window};
	const auto id = window.id();
	TestThread producer([&] {
		std::this_thread::sleep_for(50ms);
		events.publish({KeyPressed{44}, {id, ladybyte::platform::DeviceId{0}, true}});
	});

	const auto deadline = eventTime() + 2s;
	while (true) {
		const auto remaining = deadline - eventTime();
		if (remaining <= Nanoseconds::zero() || !waiter.wait(remaining, windows) ||
		    !window.poll() || eventTime() >= deadline) {
			return false;
		}
		for (const auto& event : events.take()) {
			if (event.metadata.synthetic && event.is<KeyPressed>()) {
				return true;
			}
		}
	}
}
#endif

#if defined(__linux__) && !defined(__ANDROID__)
static std::map<ino_t, int> connectedSockets() {
	std::map<ino_t, int> result;
	for (const auto& entry : std::filesystem::directory_iterator("/proc/self/fd")) {
		const int fd = std::stoi(entry.path().filename().string());
		sockaddr_storage address{};
		socklen_t length = sizeof(address);
		struct stat status{};
		if (getpeername(fd, reinterpret_cast<sockaddr*>(&address), &length) == 0 &&
		    fstat(fd, &status) == 0) {
			result.emplace(status.st_ino, fd);
		}
	}
	return result;
}

static bool checkSharedConnection(WindowConfig config) {
	using namespace std::chrono_literals;

	const auto before = connectedSockets();
	{
		Context context;
		const auto initial = context.get_capabilities();
		if (!initial.fully_supports(PlatformCapability::MultipleWindows)) {
			return false;
		}
		EventQueue events;
		Window first{context}, second{context};
		config.title = "Ladybyte shared connection A";
		if (!first.open(config, events)) {
			return false;
		}
		const auto opened = connectedSockets();
		if (opened.size() <= before.size() || opened.size() > before.size() + 2) {
			return false;
		}
		config.title = "Ladybyte shared connection B";
		if (!second.open(config, events) || second.backend() != first.backend() ||
		    connectedSockets() != opened) {
			return false;
		}

		EventWaiter waiter{context, events};
		// With two Wayland surfaces, preparing the same display twice would
		// leave an unmatched read or block this wait.
		const std::array windows{&first, &second};
		if (!waiter || !first.poll()) {
			return false;
		}
		events.clear();
		if (!waiter.wait(10ms, windows)) {
			return false;
		}

		if (second.backend() == WindowBackend::X11) {
			// A native UnmapNotify for the second window must be delivered
			// once, even though only the first window pumps the connection.
			if (!second.hide()) {
				return false;
			}
			const auto deadline = eventTime() + 2s;
			int hidden{};
			do {
				const auto remaining = deadline - eventTime();
				if (remaining <= Nanoseconds{} || !waiter.wait(remaining, windows) ||
				    !first.poll()) {
					return false;
				}
				for (const auto& event : events.take()) {
					const auto* properties = event.get<WindowPropertiesChanged>();
					if (properties && properties->visible == false) {
						if (event.metadata.window != second.id()) {
							return false;
						}
						++hidden;
					}
				}
			} while (hidden == 0);
			if (hidden != 1) {
				return false;
			}
		}

		first.close();
		if (!second.poll() || connectedSockets() != opened) {
			return false;
		}
		second.close();
		if (connectedSockets() != opened) {
			return false;
		}
		if (!first.open(config, events) || !second.open(config, events) || !first.poll() ||
		    connectedSockets() != opened) {
			return false;
		}

		// Interrupt only this client's connection, leaving the server
		// available for the context and window recreation checks below.
		const auto capability = first.backend() == WindowBackend::X11
		                            ? PlatformCapability::WindowPositioning
		                            : PlatformCapability::MonitorHotplug;
		if (!context.supports(capability)) {
			return false;
		}
		for (const auto& [inode, fd] : opened) {
			if (!before.contains(inode) && ::shutdown(fd, SHUT_RDWR) != 0) {
				return false;
			}
		}
		events.clear();
		if (waiter.wait(10ms, windows) || first.poll() || second.poll() ||
		    context.supports(capability) || !initial.supports(capability)) {
			return false;
		}
	}
	return connectedSockets() == before;
}
#endif

int main(int argc, char** argv) {
	WindowConfig config;
	config.title = "LadyByte test";
	WindowBackend expected = WindowBackend::Auto;
	if (argc > 1) {
		const std::string_view name = argv[1];
		if (name == "wayland") {
			expected = WindowBackend::Wayland;
		} else if (name == "x11") {
			expected = WindowBackend::X11;
		} else {
			return 1;
		}
		if (argc == 2) {
			config.backend = expected;
		} else if (argc != 3 || std::string_view(argv[2]) != "auto") {
			return 1;
		}
	}

#if defined(__linux__) && !defined(__ANDROID__)
	if (!checkSharedConnection(config)) {
		return 10;
	}
#endif

	EventQueue events;
	Context platform;
	Window window{platform};
	for (int i = 0; i < 2; ++i) {
		if (!window.open(config, events) || !window.poll() || window.open(config)) {
			return 2;
		}
		if (window.backend() == WindowBackend::Automatic) {
			return 3;
		}
		if (expected != WindowBackend::Auto && window.backend() != expected) {
			return 4;
		}
		std::vector<uint32_t> pixels(config.width * config.height, 0xff204080);
		if (window.present({config.width,
		                    config.height,
		                    config.width * 4,
		                    std::as_bytes(std::span(pixels))}) != Presentation::presented) {
			return 6;
		}
		if (!window.poll()) {
			return 7;
		}
		window.close();
		if (window.poll()) {
			return 5;
		}
		auto batch = events.take();
		if (batch.empty() || !batch.front().is<WindowCreated>() ||
		    !batch.back().is<WindowDestroyed>()) {
			return 8;
		}
	}
#ifndef __EMSCRIPTEN__
	if (!waitForPublication(platform, config)) {
		return 9;
	}
#endif
}
