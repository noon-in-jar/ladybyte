#include "surface.h"
#include <X11/Xlib.h>
#include <X11/Xutil.h>

namespace ladybyte::app::detail {

	struct XSurface final : Surface {
		XSurface() : Surface(WindowBackend::X11) {
		}
		Display *display = XOpenDisplay(nullptr);
		::Window window	 = 0;
		Atom	 protocols{}, remove{};

		~XSurface() override {
			if (window)
				XDestroyWindow(display, window);
			if (display)
				XCloseDisplay(display);
		}

		bool poll() override {
			while (XPending(display)) {
				XEvent event;
				XNextEvent(display, &event);
				if (event.type == DestroyNotify) {
					window = 0;
					return false;
				}
				if (event.type == ClientMessage &&
					event.xclient.message_type == protocols &&
					static_cast<Atom>(event.xclient.data.l[0]) == remove)
					return false;
			}
			return true;
		}
	};

	Owned createX11(const WindowConfig &config) {
		auto  surface = std::make_unique<XSurface>();
		auto *display = surface->display;
		if (!display)
			return {};
		auto window = XCreateSimpleWindow(
			display, DefaultRootWindow(display), 0, 0, config.width,
			config.height, 0, 0, BlackPixel(display, DefaultScreen(display)));
		if (!window)
			return {};
		surface->window = window;
		XSelectInput(display, window, StructureNotifyMask);
		surface->protocols = XInternAtom(display, "WM_PROTOCOLS", False);
		surface->remove	   = XInternAtom(display, "WM_DELETE_WINDOW", False);
		XSetWMProtocols(display, window, &surface->remove, 1);
		XStoreName(display, window, config.title.c_str());
		XChangeProperty(
			display, window, XInternAtom(display, "_NET_WM_NAME", False),
			XInternAtom(display, "UTF8_STRING", False), 8, PropModeReplace,
			reinterpret_cast<const unsigned char *>(config.title.data()),
			config.title.size());
		XSizeHints hints{};
		hints.flags		= PMinSize | PMaxSize;
		hints.min_width = hints.max_width = config.width;
		hints.min_height = hints.max_height = config.height;
		XSetWMNormalHints(display, window, &hints);
		XMapWindow(display, window);
		XFlush(display);
		return surface;
	}

} // namespace ladybyte::app::detail
