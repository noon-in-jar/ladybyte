#include <ladybyte/platform.h>

#ifdef LADYBYTE_HAS_APP
#include <ladybyte/app/application.h>
#endif

#include <memory>
#include <string_view>
#include <thread>

using namespace ladybyte::platform;

int main(int argc, char** argv) {
	if (argc != 2) {
		return 1;
	}
	const std::string_view mode = argv[1];
	auto context = std::make_unique<Context>();
	if (!context->is_initialized()) {
		return 2;
	}

	if (mode == "closed-window") {
		Window window{*context};
		if (!window.open({.backend = WindowBackend::Headless})) {
			return 3;
		}
		window.close();
		context.reset();
	} else if (mode == "waiter") {
		EventQueue queue;
		EventWaiter waiter{*context, queue};
		context.reset();
	} else if (mode == "uninitialized-context") {
		auto duplicate = std::make_unique<Context>();
		if (duplicate->is_initialized()) {
			return 4;
		}
		EventQueue queue;
		EventWaiter inactive{*duplicate, queue};
		if (inactive) {
			return 5;
		}
		duplicate.reset();
#ifdef LADYBYTE_HAS_APP
	} else if (mode == "stopped-app") {
		ladybyte::app::Application app{*context};
		if (!app.start() || !app.open({.backend = WindowBackend::Headless})) {
			return 6;
		}
		app.shutdown();
		context.reset();
#endif
	} else if (mode == "wrong-thread") {
		std::thread worker([&] {
			context.reset();
		});
		worker.join();
	} else if (mode == "recreate") {
		Context duplicate;
		if (duplicate.is_initialized()) {
			return 7;
		}
		EventQueue inactiveQueue;
		EventWaiter inactive{duplicate, inactiveQueue};
		{
			EventQueue queue;
			EventWaiter waiter{*context, queue};
			Window window{*context};
			if (!window.open({.backend = WindowBackend::Headless})) {
				return 8;
			}
#ifdef LADYBYTE_HAS_APP
			ladybyte::app::Application app{*context};
			if (!app.start()) {
				return 9;
			}
#endif
		}
		context.reset();
		Context next;
		return next.is_initialized() ? 0 : 10;
	} else {
		return 1;
	}

	// Fatal scenarios must terminate before reaching this point.
	return 0;
}
