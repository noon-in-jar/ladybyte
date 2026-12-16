#include <ladybyte/platform.h>

int main() {
	using namespace ladybyte::platform;
	Context context;
	Window window{context};
	if (!window.open({.title = "Ladybyte standalone window"})) {
		return 1;
	}

	const auto id = window.id();
	bool running = true;
	while (running) {
		const auto result = context.waitEvents();
		if (result != EventLoopResult::Succeeded && result != EventLoopResult::Interrupted) {
			return 1;
		}

		Event event;
		while (context.nextEvent(event)) {
			if (event.is<ApplicationQuitRequested>()) {
				running = false;
			}
			if (event.metadata.window == id && event.is<WindowCloseRequested>()) {
				window.resolveCloseRequest(true);
			}
			if (event.metadata.window == id && event.is<WindowDestroyed>()) {
				running = false;
			}
		}
	}
}
