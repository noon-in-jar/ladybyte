#include "surface.h"
#include <android/native_window.h>

namespace ladybyte::app::detail {

	struct AndroidSurface final : Surface {
		explicit AndroidSurface(ANativeWindow *host) :
			Surface(WindowBackend::Android), window(host) {
			ANativeWindow_acquire(window);
		}
		~AndroidSurface() override {
			ANativeWindow_release(window);
		}
		bool poll() override {
			return ANativeWindow_getWidth(window) > 0 &&
				   ANativeWindow_getHeight(window) > 0;
		}
		ANativeWindow *window;
	};

	Owned createNative(const WindowConfig &config) {
		if (!config.host || (config.backend != WindowBackend::Automatic &&
							 config.backend != WindowBackend::Android))
			return {};
		auto surface = std::make_unique<AndroidSurface>(
			static_cast<ANativeWindow *>(config.host));
		if (!surface->poll())
			return {};
		return surface;
	}

} // namespace ladybyte::app::detail
