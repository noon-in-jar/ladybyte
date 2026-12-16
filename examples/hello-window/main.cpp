#include <ladybyte/platform/window.h>

#include <chrono>
#include <thread>

int main() {
	ladybyte::platform::Context platform;
	ladybyte::platform::Window window{platform};
	if (!window.open({.title = "First window", .width = 960, .height = 540})) {
		return 1;
	}

	while (window.poll()) {
		std::this_thread::sleep_for(std::chrono::milliseconds(16));
	}
}
