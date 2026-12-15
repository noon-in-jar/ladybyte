#include <ladybyte/core/types.h>
#include <X11/Xatom.h>
#include <X11/XKBlib.h>
#include <X11/Xutil.h>
#include <bit>
#include <ladybyte/app/detail/keys.h>
#include <ladybyte/app/detail/surface.h>
#include <poll.h>
#include <set>
#ifdef LADYBYTE_XINPUT2
#include <X11/extensions/XInput2.h>
#endif

namespace ladybyte::app::detail {

	struct XSurface final : Surface {
		XSurface() : Surface(WindowBackend::X11) {
		}
		bool				 touchEnabled{};
		PlatformCapabilities features() const override {
			auto caps  = Surface::features();
			caps.touch = touchEnabled;
			caps.text  = ic != nullptr;
			return caps;
		}
		Display *display = XOpenDisplay(nullptr);
		::Window window	 = 0;
		Atom	 protocols{}, remove{};
		Atom wmState{}, fullscreenState{}, aboveState{}, modalState{}, hiddenState{};
		Atom maximizedVert{}, maximizedHorz{}, activeWindow{};

		void observeModes() {
			Atom type{};
			int format{};
			unsigned long count{}, remaining{};
			unsigned char *data{};
			if (XGetWindowProperty(display, window, wmState, 0, 1024, False,
								   XA_ATOM, &type, &format, &count, &remaining,
								   &data) != Success)
				return;
			WindowPropertiesChanged properties{
				.fullscreen = false, .alwaysOnTop = false, .modal = false,
			};
			bool hidden{}, vertical{}, horizontal{};
			if (type == XA_ATOM && format == 32) {
				auto atoms = reinterpret_cast<const Atom *>(data);
				for (unsigned long i = 0; i < count; ++i) {
					if (atoms[i] == fullscreenState)
						properties.fullscreen = true;
					if (atoms[i] == aboveState)
						properties.alwaysOnTop = true;
					if (atoms[i] == modalState)
						properties.modal = true;
					hidden |= atoms[i] == hiddenState;
					vertical |= atoms[i] == maximizedVert;
					horizontal |= atoms[i] == maximizedHorz;
				}
			}
			if (data)
				XFree(data);
			emit(properties);
			if (hidden)
				emit(WindowMinimized{});
			else if (vertical && horizontal)
				emit(WindowMaximized{});
			else
				emit(WindowRestored{});
		}
		void attached() override {
			XWindowAttributes attributes{};
			if (XGetWindowAttributes(display, window, &attributes))
				emit(WindowPropertiesChanged{
					.visible = attributes.map_state == IsViewable,
					.displayId = static_cast<DisplayId>(RootWindowOfScreen(attributes.screen)),
				});
			observeModes();
		}
		bool sendRequest(Atom message, long first, long second, long third, long fourth) {
			XEvent event{};
			event.xclient.type = ClientMessage;
			event.xclient.window = window;
			event.xclient.message_type = message;
			event.xclient.format = 32;
			event.xclient.data.l[0] = first;
			event.xclient.data.l[1] = second;
			event.xclient.data.l[2] = third;
			event.xclient.data.l[3] = fourth;
			const bool sent = XSendEvent(display, DefaultRootWindow(display), False,
				SubstructureRedirectMask | SubstructureNotifyMask, &event) != 0;
			XFlush(display);
			return sent;
		}
		bool perform(WindowAction action) override {
			switch (action) {
				case WindowAction::fullscreen:
					return sendRequest(wmState, 2, fullscreenState, 0, 1);
				case WindowAction::alwaysOnTop:
					return sendRequest(wmState, 2, aboveState, 0, 1);
				case WindowAction::maximize:
					return sendRequest(wmState, 1, maximizedVert, maximizedHorz, 1);
				case WindowAction::restore:
					XMapWindow(display, window);
					return sendRequest(wmState, 0, maximizedVert, maximizedHorz, 1);
				case WindowAction::activate:
					return sendRequest(activeWindow, 1, CurrentTime, 0, 0);
				case WindowAction::show:
					XMapWindow(display, window);
					break;
				case WindowAction::hide:
					if (!XWithdrawWindow(display, window, DefaultScreen(display)))
						return false;
					break;
				case WindowAction::minimize:
					if (!XIconifyWindow(display, window, DefaultScreen(display)))
						return false;
					break;
				default:
					return false;
			}
			XFlush(display);
			return true;
		}


#ifdef LADYBYTE_XINPUT2
		int	 xi = -1;
		void enableTouch() {
			int event, error, major = 2, minor = 2;
			if (!XQueryExtension(display, "XInputExtension", &xi, &event,
								 &error) ||
				XIQueryVersion(display, &major, &minor) != Success ||
				major < 2 || (major == 2 && minor < 2))
				return;
			unsigned char bits[XIMaskLen(XI_TouchEnd)]{};
			XISetMask(bits, XI_TouchBegin);
			XISetMask(bits, XI_TouchUpdate);
			XISetMask(bits, XI_TouchEnd);
			XIEventMask mask{XIAllMasterDevices, int(sizeof bits), bits};
			touchEnabled = XISelectEvents(display, window, &mask, 1) == Success;
		}
		void touch(XGenericEventCookie &cookie) {
			if (cookie.extension != xi || !XGetEventData(display, &cookie))
				return;
			if (cookie.evtype >= XI_TouchBegin &&
				cookie.evtype <= XI_TouchEnd) {
				auto &e = *static_cast<XIDeviceEvent *>(cookie.data);
				Point p{e.event_x, e.event_y};
				if (cookie.evtype == XI_TouchBegin)
					emit(TouchStarted{e.detail, p}, e.sourceid);
				else if (cookie.evtype == XI_TouchUpdate)
					emit(TouchMoved{e.detail, p}, e.sourceid);
				else
					emit(TouchEnded{e.detail, p}, e.sourceid);
			}
			XFreeEventData(display, &cookie);
		}
#endif
		XIM				   im{};
		XIC				   ic{};
		std::set<unsigned> held;
		int				   descriptor() const override {
			return ConnectionNumber(display);
		}
		short prepare() override {
			return POLLIN;
		}
		bool finish(short flags) override {
			return !(flags & (POLLERR | POLLHUP | POLLNVAL));
		}
		void translate(XEvent &e) {
			switch (e.type) {
				case Expose:
					if (!e.xexpose.count)
						requestRedraw();
					break;
#ifdef LADYBYTE_XINPUT2
				case GenericEvent:
					touch(e.xcookie);
					break;
#endif
				case FocusIn:
					if (ic)
						XSetICFocus(ic);
					emit(WindowFocused{});
					break;
				case FocusOut:
					if (ic)
						XUnsetICFocus(ic);
					held.clear();
					emit(WindowUnfocused{});
					break;
				case VisibilityNotify:
					emit(WindowPropertiesChanged{
						.occluded = e.xvisibility.state == VisibilityFullyObscured,
					});
					break;
				case MapNotify:
					emit(WindowPropertiesChanged{.visible = true});
					break;
				case UnmapNotify:
					emit(WindowPropertiesChanged{.visible = false});
					break;
				case PropertyNotify:
					if (e.xproperty.atom == wmState)
						observeModes();
					break;
				case ConfigureNotify:
					emit(WindowMoved{e.xconfigure.x, e.xconfigure.y});
					emit(
						WindowResized{e.xconfigure.width, e.xconfigure.height});
					emit(FramebufferResized{e.xconfigure.width,
											e.xconfigure.height});
					break;
				case MappingNotify:
					XRefreshKeyboardMapping(&e.xmapping);
					emit(KeyboardLayoutChanged{});
					break;
				case KeyPress:
				case KeyRelease: {
					auto	&k	  = e.xkey;
					unsigned code = k.keycode;
					unsigned mods = !!(k.state & ShiftMask) |
									(!!(k.state & ControlMask) << 1) |
									(!!(k.state & Mod1Mask) << 2) |
									(!!(k.state & Mod4Mask) << 3);
					KeySym	 sym{};
					unsigned consumed{};
					XkbLookupKeySym(display, code, k.state, &consumed, &sym);
					if (e.type == KeyRelease) {
						held.erase(code);
						emit(KeyReleased{scanPosition(code - 8), unsigned(sym),
										 mods});
						break;
					}
					if (held.insert(code).second)
						emit(KeyPressed{scanPosition(code - 8), unsigned(sym),
										mods});
					else
						emit(KeyRepeated{scanPosition(code - 8), unsigned(sym),
										 mods});
					if (ic) {
						Status		status;
						std::string value(64, 0);
						int			n =
							Xutf8LookupString(ic, &k, value.data(),
											  value.size(), nullptr, &status);
						if (status == XBufferOverflow) {
							value.resize(n);
							n = Xutf8LookupString(ic, &k, value.data(), n,
												  nullptr, &status);
						}
						if (n > 0 &&
							(status == XLookupChars || status == XLookupBoth)) {
							value.resize(n);
							emit(TextInput{std::move(value)});
						}
					}
					break;
				}
				case MotionNotify:
					motion({core::f64(e.xmotion.x), core::f64(e.xmotion.y)});
					break;
				case EnterNotify:
					emit(MouseEntered{}, 1);
					break;
				case LeaveNotify:
					previous.reset();
					emit(MouseLeft{}, 1);
					break;
				case ButtonPress:
				case ButtonRelease: {
					auto b = e.xbutton.button;
					if (b >= 4 && b <= 7) {
						if (e.type == ButtonPress)
							emit(MouseScrolled{{core::f64(b == 7) - core::f64(b == 6),
												core::f64(b == 5) -
													core::f64(b == 4)}},
								 1);
						break;
					}
					if (!b || b > 9)
						break;
					auto  button = static_cast<Button>(b <= 3 ? b - 1 : b - 5);
					Point p{core::f64(e.xbutton.x), core::f64(e.xbutton.y)};
					if (e.type == ButtonPress)
						emit(MouseButtonPressed{button, p}, 1);
					else
						emit(MouseButtonReleased{button, p}, 1);
					break;
				}
			}
		}
		~XSurface() override {
			if (ic)
				XDestroyIC(ic);
			if (im)
				XCloseIM(im);
			if (window)
				XDestroyWindow(display, window);
			if (display)
				XCloseDisplay(display);
		}

		Presentation present(PixelBuffer p) override {

			if (!window)
				return Presentation::unavailable;
			auto screen = DefaultScreen(display);
			auto im = XCreateImage(display, DefaultVisual(display, screen),
								   DefaultDepth(display, screen), ZPixmap, 0,
								   reinterpret_cast<char *>(
									   const_cast<core::Byte *>(p.bytes.data())),
								   p.width, p.height, 32, p.stride);
			if (!im)
				return Presentation::failed;
			bool valid = im->bits_per_pixel == 32 && im->red_mask == 0xff0000 &&
						 im->green_mask == 0xff00 && im->blue_mask == 255;
			if (valid) {
				im->byte_order = std::endian::native == std::endian::little
									 ? LSBFirst
									 : MSBFirst;
				XPutImage(display, window, DefaultGC(display, screen), im, 0, 0,
						  0, 0, p.width, p.height);
				XFlush(display);
			}
			im->data = nullptr;
			XDestroyImage(im);
			return valid ? Presentation::presented : Presentation::unsupported;
		}
		bool poll() override {
			while (XPending(display)) {
				XEvent event;
				XNextEvent(display, &event);
				if (XFilterEvent(&event, None))
					continue;
				translate(event);
				if (event.type == DestroyNotify) {
					window = 0;
					return false;
				}
				if (event.type == ClientMessage &&
					event.xclient.message_type == protocols &&
					static_cast<Atom>(event.xclient.data.l[0]) == remove &&
					!requestClose())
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
		XSelectInput(display, window,
					 ExposureMask | StructureNotifyMask | KeyPressMask |
						 KeyReleaseMask | FocusChangeMask | ButtonPressMask |
						 ButtonReleaseMask | PointerMotionMask |
						 EnterWindowMask | LeaveWindowMask | PropertyChangeMask | VisibilityChangeMask);
#ifdef LADYBYTE_XINPUT2
		surface->enableTouch();
#endif
		Bool supported{};
		XkbSetDetectableAutoRepeat(display, True, &supported);
		surface->im = XOpenIM(display, nullptr, nullptr, nullptr);
		if (surface->im)
			surface->ic = XCreateIC(
				surface->im, XNInputStyle, XIMPreeditNothing | XIMStatusNothing,
				XNClientWindow, window, XNFocusWindow, window, nullptr);
		surface->protocols = XInternAtom(display, "WM_PROTOCOLS", False);
		surface->remove	   = XInternAtom(display, "WM_DELETE_WINDOW", False);
		XSetWMProtocols(display, window, &surface->remove, 1);
		surface->wmState = XInternAtom(display, "_NET_WM_STATE", False);
		surface->fullscreenState = XInternAtom(display, "_NET_WM_STATE_FULLSCREEN", False);
		surface->aboveState = XInternAtom(display, "_NET_WM_STATE_ABOVE", False);
		surface->modalState = XInternAtom(display, "_NET_WM_STATE_MODAL", False);
		surface->hiddenState = XInternAtom(display, "_NET_WM_STATE_HIDDEN", False);
		surface->maximizedVert = XInternAtom(display, "_NET_WM_STATE_MAXIMIZED_VERT", False);
		surface->maximizedHorz = XInternAtom(display, "_NET_WM_STATE_MAXIMIZED_HORZ", False);
		surface->activeWindow = XInternAtom(display, "_NET_ACTIVE_WINDOW", False);
		XStoreName(display, window, config.title.c_str());
		XChangeProperty(
			display, window, XInternAtom(display, "_NET_WM_NAME", False),
			XInternAtom(display, "UTF8_STRING", False), 8, PropModeReplace,
			reinterpret_cast<const unsigned char *>(config.title.data()),
			config.title.size());
		XMapWindow(display, window);
		XFlush(display);
		return surface;
	}

} // namespace ladybyte::app::detail
