#include "surface.h"
#include <limits>

namespace ladybyte::app {

	Window::Window()  = default;
	Window::~Window() = default;

	bool Window::open(const WindowConfig &config) {
		// Keep four-byte strides and buffer sizes representable by native
		// signed APIs.
		if (surface_ || config.width <= 0 || config.height <= 0 ||
			config.width >
				std::numeric_limits<int>::max() / 4 / config.height ||
			config.width > 32767 || config.height > 32767 ||
			config.title.contains('\0')) {
			return false;
		}
#if defined(LADYBYTE_WAYLAND) || defined(LADYBYTE_X11)
		const bool automatic = config.backend == WindowBackend::Automatic;
#ifdef LADYBYTE_WAYLAND
		if (automatic || config.backend == WindowBackend::Wayland)
			surface_ = detail::createWayland(config);
#endif
#ifdef LADYBYTE_X11
		if (!surface_ && (automatic || config.backend == WindowBackend::X11))
			surface_ = detail::createX11(config);
#endif
#else
		surface_ = detail::createNative(config);
#endif
		return surface_ != nullptr;
	}

	bool Window::poll() {
		if (surface_ && !surface_->poll())
			close();
		return surface_ != nullptr;
	}

	void Window::close() noexcept {
		surface_.reset();
	}

	WindowBackend Window::backend() const noexcept {
		return surface_ ? surface_->backend : WindowBackend::Automatic;
	}

} // namespace ladybyte::app
