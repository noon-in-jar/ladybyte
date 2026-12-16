#include <ladybyte/app.h>
#include <ladybyte/app/dispatcher.h>
#include <ladybyte/app/events.h>
#include <ladybyte/app/window.h>
#include <ladybyte/platform.h>

#include <type_traits>

static_assert(std::is_same_v<ladybyte::app::Window, ladybyte::platform::Window>);
static_assert(std::is_same_v<ladybyte::app::Event, ladybyte::platform::Event>);

int main() {
	using namespace ladybyte::app;
	ladybyte::platform::Context platform;
	Application app{platform};
	if (!app.start() || !app.open({.backend = WindowBackend::Headless}) ||
	    app.publisher()->publish({ApplicationQuitRequested{}}) != Publication::Published) {
		return 1;
	}
	return app.run(Execution::eventDriven) ? 0 : 2;
}
