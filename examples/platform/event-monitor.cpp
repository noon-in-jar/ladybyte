#include <iostream>
#include <ladybyte/platform.h>

int main() {
    using namespace ladybyte::platform;
    EventQueue events;
    Context platform;
    Window window{platform};
	if (!window.open({.backend = WindowBackend::Headless}, events))
		return 1;

    window.close();
    for (const auto &event : events.take())
		std::cout << event.metadata.sequence
				  << " window=" << event.metadata.window.value
				  << " category=" << static_cast<int>(category(event)) << '\n';
}
