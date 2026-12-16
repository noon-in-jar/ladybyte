#include <ladybyte/platform.h>

#include <array>

#if defined(LADYBYTE_HAS_APP) || __has_include(<ladybyte/app/application.h>)
#error Platform exposes App
#endif

int main() {
	using namespace ladybyte::platform;
	EventQueue events;
	WindowId id;
	{
		Context platform;
		Window window{platform};
		const WindowConfig config{.width = 1, .height = 1, .backend = WindowBackend::Headless};
		if (!window.open(config, events) || !window.poll() ||
		    window.backend() != WindowBackend::Headless || !window.features().blockingWait ||
		    window.show() || window.open(config)) {
			return 1;
		}

		id = window.id();
		const std::array<ladybyte::core::u32, 1> pixel{0xff112233};
		if (window.present({1, 1, 4, std::as_bytes(std::span(pixel))}) != Presentation::presented ||
		    window.framebuffer().bytes.size() != 4) {
			return 2;
		}
	}
	const auto batch = events.take();
	if (batch.size() != 4 || !batch[0].is<WindowCreated>() || !batch[1].is<SurfaceCreated>() ||
	    !batch[2].is<SurfaceDestroyed>() || !batch[3].is<WindowDestroyed>()) {
		return 3;
	}
	for (std::size_t i = 0; i < batch.size(); ++i) {
		if (batch[i].metadata.window != id || batch[i].metadata.sequence != i + 1) {
			return 4;
		}
	}
}
