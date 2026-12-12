#include "surface.h"
#include <emscripten.h>

namespace ladybyte::app::detail {

	EM_JS(bool, configureCanvas,
		  (const char *selector, const char *title, int width, int height), {
			  try {
				  const canvas = document.querySelector(UTF8ToString(selector));
				  if (!(canvas instanceof HTMLCanvasElement))
					  return false;
				  canvas.width	 = width;
				  canvas.height	 = height;
				  document.title = UTF8ToString(title);
				  return true;
			  } catch (error) {
				  return false;
			  }
		  });

	EM_JS(bool, hasCanvas, (const char *selector), {
		return document.querySelector(UTF8ToString(selector))
			instanceof HTMLCanvasElement;
	});

	struct Browser final : Surface {
		explicit Browser(const std::string &value) :
			Surface(WindowBackend::Web), selector(value) {
		}
		bool poll() override {
			return hasCanvas(selector.c_str());
		}
		std::string selector;
	};

	Owned createNative(const WindowConfig &config) {
		if (config.backend != WindowBackend::Automatic &&
			config.backend != WindowBackend::Web)
			return {};
		if (config.canvas.find('\0') != std::string::npos ||
			!configureCanvas(config.canvas.c_str(), config.title.c_str(),
							 config.width, config.height))
			return {};
		return std::make_unique<Browser>(config.canvas);
	}

} // namespace ladybyte::app::detail
