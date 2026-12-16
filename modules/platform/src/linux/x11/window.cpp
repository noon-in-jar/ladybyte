#include <X11/XKBlib.h>
#include <X11/Xatom.h>
#include <X11/Xlibint.h>
#ifdef LADYBYTE_XRANDR
#include <X11/extensions/Xrandr.h>
#endif
#include <algorithm>
#include <vector>
#undef min
#undef max
#include <ladybyte/core/io/logging/logger.h>
#include <ladybyte/core/types.h>

#include <bit>
#include <limits>
#include <map>
#include <ranges>
#include <set>

#include <X11/Xutil.h>
#include <detail/keys.h>
#include <detail/linux/connection.h>
#include <detail/surface.h>
#include <poll.h>
#ifdef LADYBYTE_XINPUT2
#include <X11/extensions/XInput2.h>
#endif

namespace ladybyte::platform::detail {

	struct XSurface;

	struct XConnection final : LinuxConnection {
		WindowBackend displayBackend() const noexcept override {
			return WindowBackend::X11;
		}

		::Display* display{};
		std::map<::Window, XSurface*> windows;
		XIM inputMethod{};
		Atom protocols{}, remove{};
		Atom wmState{}, fullscreenState{}, aboveState{}, modalState{}, hiddenState{};
		Atom maximizedVert{}, maximizedHorz{}, activeWindow{}, wmName{}, utf8{};
#ifdef LADYBYTE_XINPUT2
		int xi = -1;
		std::map<int, DeviceId> touchDevices;
		void retireTouchDevice(int native);

		DeviceId touchDevice(int native, bool begin) {
			if (auto found = touchDevices.find(native); found != touchDevices.end()) {
				return found->second;
			}
			if (!begin) {
				return {};
			}
			const auto id = allocateIdentity<DeviceId>();
			if (!id) {
				return {};
			}
			touchDevices.emplace(native, id);
			publish(DeviceConnected{DeviceType::Touch}, id);
			return id;
		}
#endif
#ifdef LADYBYTE_XRANDR
		int randrEventBase{}, randrErrorBase{};
		bool randrEventsSupported{};
#endif
		Atom wmSupported{};
		bool wmFullscreen{}, wmAbove{}, wmMaximize{};
		bool lost{};
		bool displaySnapshotValid{};
		core::u64 primary{};

		bool primaryDisplayAvailable() const noexcept override {
			return connectionHealthy();
		}

		core::u64 primaryDisplayKey() const noexcept override {
			return primary;
		}

		bool connectionHealthy() const noexcept override {
			return !lost && display;
		}

		bool displayEnumerationAvailable() const noexcept override {
			return connectionHealthy();
		}

		bool displaySnapshotAvailable() const noexcept override {
			return connectionHealthy() && displaySnapshotValid;
		}

		bool displayHotplugAvailable() const noexcept override {
#ifdef LADYBYTE_XRANDR
			return connectionHealthy() && randrEventsSupported;
#else
			return false;
#endif
		}

		bool refreshDisplaySnapshot() noexcept override {
			try {
				return checkConnection() && refreshMonitors();
			} catch (...) {
				return false;
			}
		}

		void displayIdentitiesChanged(const std::map<core::u64, DisplayId>&) noexcept override;

		void observed() override {
			refreshMonitors(false);
		}

		bool enumerateMonitors(std::vector<core::u64>& monitors, core::u64& selected) const {
			selected = RootWindow(display, DefaultScreen(display));
#ifdef LADYBYTE_XRANDR
			int eventBase{}, errorBase{};
			if (XRRQueryExtension(display, &eventBase, &errorBase)) {
				int major{}, minor{};
				if (!XRRQueryVersion(display, &major, &minor)) {
					return false;
				}
				if (major < 1 || (major == 1 && minor < 5)) {
					for (int screen = 0; screen < ScreenCount(display); ++screen) {
						monitors.push_back(RootWindow(display, screen));
					}
					return true;
				}
				selected = 0;
				for (int screen = 0; screen < ScreenCount(display); ++screen) {
					std::unique_ptr<XRRScreenResources, decltype(&XRRFreeScreenResources)>
					    resources(
					        XRRGetScreenResourcesCurrent(display, RootWindow(display, screen)),
					        XRRFreeScreenResources);
					if (!resources) {
						return false;
					}
					int count{};
					std::unique_ptr<XRRMonitorInfo, decltype(&XRRFreeMonitors)> native(
					    XRRGetMonitors(display, RootWindow(display, screen), True, &count),
					    XRRFreeMonitors);
					if (!native) {
						return false;
					}
					for (int i = 0; i < count; ++i) {
						const auto key = (core::u64(screen) << 32) | native.get()[i].name;
						monitors.push_back(key);
						if (screen == DefaultScreen(display) && native.get()[i].primary) {
							selected = key;
						}
					}
				}
			} else {
				for (int screen = 0; screen < ScreenCount(display); ++screen) {
					monitors.push_back(RootWindow(display, screen));
				}
			}
#else
			for (int screen = 0; screen < ScreenCount(display); ++screen) {
				monitors.push_back(RootWindow(display, screen));
			}
#endif
			return true;
		}

		bool refreshMonitors(bool announce = true) noexcept {
			try {
				std::vector<core::u64> monitors;
				core::u64 selected{};
				if (!enumerateMonitors(monitors, selected)) {
					return false;
				}
				if (!syncDisplays(WindowBackend::X11, monitors, announce)) {
					return false;
				}
				primary = selected;
				displaySnapshotValid = true;
				return true;
			} catch (...) {
				return false;
			}
		}

		~XConnection() override {
			if (display) {
				checkConnection();
				if (inputMethod) {
					XCloseIM(inputMethod);
				}
				XCloseDisplay(display);
			}
		}

		bool initialize() {
			display = XOpenDisplay(nullptr);
			if (!display) {
				return false;
			}
#ifdef LADYBYTE_XRANDR
			int major{}, minor{};
			if (XRRQueryExtension(display, &randrEventBase, &randrErrorBase) &&
			    XRRQueryVersion(display, &major, &minor) &&
			    (major > 1 || (major == 1 && minor >= 2))) {
				randrEventsSupported = true;
				for (int screen = 0; screen < ScreenCount(display); ++screen) {
					XRRSelectInput(display,
					               RootWindow(display, screen),
					               RRScreenChangeNotifyMask | RROutputChangeNotifyMask |
					                   RROutputPropertyNotifyMask);
				}
			}
#endif
			const auto atom = [&](const char* name) {
				return XInternAtom(display, name, False);
			};
			protocols = atom("WM_PROTOCOLS");
			remove = atom("WM_DELETE_WINDOW");
			wmState = atom("_NET_WM_STATE");
			wmSupported = atom("_NET_SUPPORTED");
			fullscreenState = atom("_NET_WM_STATE_FULLSCREEN");
			aboveState = atom("_NET_WM_STATE_ABOVE");
			modalState = atom("_NET_WM_STATE_MODAL");
			hiddenState = atom("_NET_WM_STATE_HIDDEN");
			maximizedVert = atom("_NET_WM_STATE_MAXIMIZED_VERT");
			maximizedHorz = atom("_NET_WM_STATE_MAXIMIZED_HORZ");
			activeWindow = atom("_NET_ACTIVE_WINDOW");
			wmName = atom("_NET_WM_NAME");
			utf8 = atom("UTF8_STRING");
			Bool supported{};
			XkbSetDetectableAutoRepeat(display, True, &supported);
#ifdef LADYBYTE_XINPUT2
			int event, error, major = 2, minor = 2;
			if (!XQueryExtension(display, "XInputExtension", &xi, &event, &error) ||
			    XIQueryVersion(display, &major, &minor) != Success || major < 2 ||
			    (major == 2 && minor < 2)) {
				xi = -1;
			}
			if (xi >= 0) {
				unsigned char bits[XIMaskLen(XI_HierarchyChanged)]{};
				XISetMask(bits, XI_HierarchyChanged);
				XISetMask(bits, XI_DeviceChanged);
				XIEventMask mask{XIAllDevices, int(sizeof bits), bits};
				if (XISelectEvents(display, DefaultRootWindow(display), &mask, 1) != Success) {
					xi = -1;
				}
			}
#endif
			if (!protocols || !remove || !wmState || !wmSupported || !fullscreenState ||
			    !aboveState || !modalState || !hiddenState || !maximizedVert || !maximizedHorz ||
			    !activeWindow || !wmName || !utf8) {
				return false;
			}
			inputMethod = XOpenIM(display, nullptr, nullptr, nullptr);
			XSelectInput(display, DefaultRootWindow(display), PropertyChangeMask);
			updateWindowManagerCapabilities();
			return true;
		}

		void describe_capabilities(CapabilityRegistry& registry) const noexcept override {
			bool touch = false;
#ifdef LADYBYTE_XINPUT2
			touch = xi >= 0;
#endif
			if (lost) {
				return;
			}
			describe_x11(registry,
			             inputMethod != nullptr,
			             touch,
#ifdef LADYBYTE_XRANDR
			             randrEventsSupported
#else
			             false
#endif
			);
			using C = PlatformCapability;
			constexpr auto partial = CapabilitySupport::Partial;
			if (wmFullscreen) {
				registry.add({C::WindowFullscreen}, partial);
			}
			if (wmAbove) {
				registry.add({C::AlwaysOnTop}, partial);
			}
			if (wmMaximize) {
				registry.add({C::WindowMaximization}, partial);
			}
		}

		void updateWindowManagerCapabilities() {
			bool fullscreen{}, above{}, vertical{}, horizontal{};
			long offset = 0;
			unsigned long remaining;
			do {
				Atom type{};
				int format{};
				unsigned long count{};
				unsigned char* data{};
				const auto result = XGetWindowProperty(display,
				                                       DefaultRootWindow(display),
				                                       wmSupported,
				                                       offset,
				                                       64,
				                                       False,
				                                       XA_ATOM,
				                                       &type,
				                                       &format,
				                                       &count,
				                                       &remaining,
				                                       &data);
				if (result != Success || type != XA_ATOM || format != 32 || !count) {
					if (data) {
						XFree(data);
					}
					break;
				}
				const auto* atoms = reinterpret_cast<const Atom*>(data);
				for (unsigned long i = 0; i < count; ++i) {
					fullscreen |= atoms[i] == fullscreenState;
					above |= atoms[i] == aboveState;
					vertical |= atoms[i] == maximizedVert;
					horizontal |= atoms[i] == maximizedHorz;
				}
				XFree(data);
				offset += static_cast<long>(count);
			} while (remaining);
			wmFullscreen = fullscreen;
			wmAbove = above;
			wmMaximize = vertical && horizontal;
			capabilities_changed();
		}

		int descriptor() const override {
			return ConnectionNumber(display);
		}

		bool checkConnection() {
			if (lost) {
				return false;
			}
			pollfd fd{descriptor(), 0, 0};
			::poll(&fd, 1, 0);
			return finish(fd.revents);
		}

		bool finish(short readiness) override {
			if (lost) {
				return false;
			}
			if (!(readiness & (POLLERR | POLLHUP | POLLNVAL)) &&
			    !(display->flags & XlibDisplayIOError)) {
				return true;
			}
			lost = true;
#ifdef LADYBYTE_XINPUT2
			while (!touchDevices.empty()) {
				retireTouchDevice(touchDevices.begin()->first);
			}
#endif
			capabilities_changed();
			// Suppress Xlib's transport during XCloseDisplay after a known
			// disconnect. Keep its process-wide error handlers untouched.
			display->flags |= XlibDisplayIOError;
			using namespace core::io::logging;
			getLogger("Ladybyte").log(LogLevel::Error, "X11 connection lost");
			return false;
		}

		short prepare(Nanoseconds& timeout) override {
			if (lost) {
				return 0;
			}
			if (XEventsQueued(display, QueuedAlready)) {
				timeout = Nanoseconds{};
			}
			return POLLIN;
		}

		bool dispatch() override;
	};

	struct XSurface final : Surface {
		unsigned long born{};

		DisplayId observeDisplay(const std::map<core::u64, DisplayId>& ids) const noexcept {
			// XSurface windows are created on DefaultRootWindow.
			const auto root = ids.find(DefaultRootWindow(display));
			if (root != ids.end()) {
				return root->second;
			}
#ifdef LADYBYTE_XRANDR
			const auto screen = core::u64(DefaultScreen(display));
			const auto monitor = ids.lower_bound(screen << 32);
			if (monitor != ids.end() && (monitor->first >> 32) == screen) {
				return monitor->second;
			}
#endif
			return {};
		}

		void refreshDisplayIdentity(const std::map<core::u64, DisplayId>& ids) noexcept {
			try {
				emit(WindowPropertiesChanged{.displayId = observeDisplay(ids)});
			} catch (...) {
			}
		}

		bool accepts(unsigned long serial) const noexcept {
			return serial - born <= std::numeric_limits<unsigned long>::max() / 2;
		}

		explicit XSurface(XConnection& backend)
		    : Surface(WindowBackend::X11),
		      connection_(backend),
		      display(backend.display) {}

		bool touchEnabled{};

		PlatformCapabilities features() const override {
			auto caps = Surface::features();
			caps.touch = touchEnabled;
			caps.text = ic != nullptr;
			return caps;
		}

		XConnection& connection_;
		::Display* const display;
		::Window window{};
		bool closed{}, redrawPending{};

		LinuxConnection* connection() const override {
			return &connection_;
		}

		bool usable() const {
			return window && !closed && !connection_.lost;
		}

		void observeModes() {
			Atom type{};
			int format{};
			unsigned long count{}, remaining{};
			unsigned char* data{};
			if (XGetWindowProperty(display,
			                       window,
			                       connection_.wmState,
			                       0,
			                       1024,
			                       False,
			                       XA_ATOM,
			                       &type,
			                       &format,
			                       &count,
			                       &remaining,
			                       &data) != Success) {
				return;
			}
			WindowPropertiesChanged properties{
			    .fullscreen = false,
			    .alwaysOnTop = false,
			    .modal = false,
			};
			bool hidden{}, vertical{}, horizontal{};
			if (type == XA_ATOM && format == 32) {
				auto atoms = reinterpret_cast<const Atom*>(data);
				for (unsigned long i = 0; i < count; ++i) {
					if (atoms[i] == connection_.fullscreenState) {
						properties.fullscreen = true;
					}
					if (atoms[i] == connection_.aboveState) {
						properties.alwaysOnTop = true;
					}
					if (atoms[i] == connection_.modalState) {
						properties.modal = true;
					}
					hidden |= atoms[i] == connection_.hiddenState;
					vertical |= atoms[i] == connection_.maximizedVert;
					horizontal |= atoms[i] == connection_.maximizedHorz;
				}
			}
			if (data) {
				XFree(data);
			}
			emit(properties);
			if (hidden) {
				emit(WindowMinimized{});
			} else if (vertical && horizontal) {
				emit(WindowMaximized{});
			} else {
				emit(WindowRestored{});
			}
		}

		void attached() override {
			XWindowAttributes attributes{};
			if (XGetWindowAttributes(display, window, &attributes)) {
				emit(WindowPropertiesChanged{
				    .visible = attributes.map_state == IsViewable,
				    .displayId = observeDisplay(connection_.displayIdentities()),
				});
			}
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
			const bool sent = XSendEvent(display,
			                             DefaultRootWindow(display),
			                             False,
			                             SubstructureRedirectMask | SubstructureNotifyMask,
			                             &event) != 0;
			XFlush(display);
			return sent;
		}

		bool perform(WindowAction action) override {
			if (!usable() || !connection_.checkConnection()) {
				return false;
			}
			switch (action) {
				case WindowAction::fullscreen:
					return sendRequest(connection_.wmState, 2, connection_.fullscreenState, 0, 1);
				case WindowAction::alwaysOnTop:
					return sendRequest(connection_.wmState, 2, connection_.aboveState, 0, 1);
				case WindowAction::maximize:
					return sendRequest(connection_.wmState,
					                   1,
					                   connection_.maximizedVert,
					                   connection_.maximizedHorz,
					                   1);
				case WindowAction::restore:
					XMapWindow(display, window);
					return sendRequest(connection_.wmState,
					                   0,
					                   connection_.maximizedVert,
					                   connection_.maximizedHorz,
					                   1);
				case WindowAction::activate:
					return sendRequest(connection_.activeWindow, 1, CurrentTime, 0, 0);
				case WindowAction::show:
					XMapWindow(display, window);
					break;
				case WindowAction::hide:
					if (!XWithdrawWindow(display, window, DefaultScreen(display))) {
						return false;
					}
					break;
				case WindowAction::minimize:
					if (!XIconifyWindow(display, window, DefaultScreen(display))) {
						return false;
					}
					break;
				default:
					return false;
			}
			XFlush(display);
			return true;
		}

#ifdef LADYBYTE_XINPUT2
		void enableTouch() {
			if (connection_.xi < 0) {
				return;
			}
			unsigned char bits[XIMaskLen(XI_TouchEnd)]{};
			XISetMask(bits, XI_TouchBegin);
			XISetMask(bits, XI_TouchUpdate);
			XISetMask(bits, XI_TouchEnd);
			XIEventMask mask{XIAllMasterDevices, int(sizeof bits), bits};
			touchEnabled = XISelectEvents(display, window, &mask, 1) == Success;
		}

		void touch(int type, const XIDeviceEvent& event) {
			Point p{event.event_x, event.event_y};
			const auto device = connection_.touchDevice(event.sourceid, type == XI_TouchBegin);
			if (!device) {
				return;
			}
			if (type == XI_TouchBegin) {
				emitTouch<TouchStarted>(event.detail, p, device);
			} else if (type == XI_TouchUpdate) {
				emitTouch<TouchMoved>(event.detail, p, device);
			} else {
				emitTouch<TouchEnded>(event.detail, p, device);
			}
		}

#endif
		XIC ic{};
		std::set<unsigned> held;

		void translate(XEvent& e) {
			switch (e.type) {
				case Expose:
					if (!e.xexpose.count) {
						redrawPending = true;
					}
					break;
				case FocusIn:
					if (ic) {
						XSetICFocus(ic);
					}
					emit(WindowFocused{});
					break;
				case FocusOut:
					if (ic) {
						XUnsetICFocus(ic);
					}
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
					if (e.xproperty.atom == connection_.wmState) {
						observeModes();
					}
					break;
				case ConfigureNotify:
					emit(WindowMoved{e.xconfigure.x, e.xconfigure.y});
					emit(WindowResized{e.xconfigure.width, e.xconfigure.height});
					emit(FramebufferResized{e.xconfigure.width, e.xconfigure.height});
					break;
				case KeyPress:
				case KeyRelease: {
					auto& k = e.xkey;
					unsigned code = k.keycode;
					unsigned mods = !!(k.state & ShiftMask) | (!!(k.state & ControlMask) << 1) |
					                (!!(k.state & Mod1Mask) << 2) | (!!(k.state & Mod4Mask) << 3);
					KeySym sym{};
					unsigned consumed{};
					XkbLookupKeySym(display, code, k.state, &consumed, &sym);
					if (e.type == KeyRelease) {
						held.erase(code);
						emit(KeyReleased{scanPosition(code - 8), unsigned(sym), mods});
						break;
					}
					if (held.insert(code).second) {
						emit(KeyPressed{scanPosition(code - 8), unsigned(sym), mods});
					} else {
						emit(KeyRepeated{scanPosition(code - 8), unsigned(sym), mods});
					}
					if (ic) {
						Status status;
						std::string value(64, 0);
						int n =
						    Xutf8LookupString(ic, &k, value.data(), value.size(), nullptr, &status);
						if (status == XBufferOverflow) {
							value.resize(n);
							n = Xutf8LookupString(ic, &k, value.data(), n, nullptr, &status);
						}
						if (n > 0 && (status == XLookupChars || status == XLookupBoth)) {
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
					emit(MouseEntered{});
					break;
				case LeaveNotify:
					previous.reset();
					emit(MouseLeft{});
					break;
				case ButtonPress:
				case ButtonRelease: {
					auto b = e.xbutton.button;
					if (b >= 4 && b <= 7) {
						if (e.type == ButtonPress) {
							emit(MouseScrolled{{core::f64(b == 7) - core::f64(b == 6),
							                    core::f64(b == 5) - core::f64(b == 4)}});
						}
						break;
					}
					if (!b || b > 9) {
						break;
					}
					auto button = static_cast<Button>(b <= 3 ? b - 1 : b - 5);
					Point p{core::f64(e.xbutton.x), core::f64(e.xbutton.y)};
					if (e.type == ButtonPress) {
						emit(MouseButtonPressed{button, p});
					} else {
						emit(MouseButtonReleased{button, p});
					}
					break;
				}
			}
		}

		~XSurface() override {
			if (window) {
				connection_.windows.erase(window);
			}
			const bool connected = connection_.checkConnection();
			if (ic) {
				XDestroyIC(ic);
			}
			if (window && connected) {
				XDestroyWindow(display, window);
				XFlush(display);
			}
		}

		Presentation present(PixelBuffer p) override {
			if (!usable() || !connection_.checkConnection()) {
				return Presentation::unavailable;
			}
			auto screen = DefaultScreen(display);
			auto im = XCreateImage(display,
			                       DefaultVisual(display, screen),
			                       DefaultDepth(display, screen),
			                       ZPixmap,
			                       0,
			                       reinterpret_cast<char*>(const_cast<core::Byte*>(p.bytes.data())),
			                       p.width,
			                       p.height,
			                       32,
			                       p.stride);
			if (!im) {
				return Presentation::failed;
			}
			bool valid = im->bits_per_pixel == 32 && im->red_mask == 0xff0000 &&
			             im->green_mask == 0xff00 && im->blue_mask == 255;
			if (valid) {
				im->byte_order = std::endian::native == std::endian::little ? LSBFirst : MSBFirst;
				XPutImage(
				    display, window, DefaultGC(display, screen), im, 0, 0, 0, 0, p.width, p.height);
				XFlush(display);
			}
			im->data = nullptr;
			XDestroyImage(im);
			return valid ? Presentation::presented : Presentation::unsupported;
		}

		bool maintain() override {
			return usable();
		}

		bool takeRedraw() override {
			return std::exchange(redrawPending, false);
		}
	};

	void XConnection::displayIdentitiesChanged(const std::map<core::u64, DisplayId>& ids) noexcept {
		for (auto& [native, surface] : windows) {
			if (surface) {
				surface->refreshDisplayIdentity(ids);
			}
		}
	}

#ifdef LADYBYTE_XINPUT2
	void XConnection::retireTouchDevice(int native) {
		const auto found = touchDevices.find(native);
		if (found == touchDevices.end()) {
			return;
		}
		const auto id = found->second;
		touchDevices.erase(found);
		for (auto& [window, surface] : windows) {
			surface->cancelContacts(id);
		}
		publish(DeviceDisconnected{DeviceType::Touch}, id);
	}
#endif

	bool XConnection::dispatch() {
		while (!lost && XPending(display)) {
			XEvent event;
			XNextEvent(display, &event);
			if (XFilterEvent(&event, None)) {
				continue;
			}
			if (event.type == PropertyNotify && event.xproperty.atom == wmSupported &&
			    event.xproperty.window == DefaultRootWindow(display)) {
				updateWindowManagerCapabilities();
				continue;
			}
#ifdef LADYBYTE_XRANDR
			if (randrEventsSupported && (event.type == randrEventBase + RRScreenChangeNotify ||
			                             event.type == randrEventBase + RRNotify)) {
				if (event.type == randrEventBase + RRScreenChangeNotify) {
					XRRUpdateConfiguration(&event);
				}
				if (!refreshMonitors()) {
					return false;
				}
				publish(DisplayConfigurationChanged{});
				continue;
			}
#endif
			if (event.type == MappingNotify) {
				XRefreshKeyboardMapping(&event.xmapping);
				for (auto& [id, surface] : windows) {
					if (!surface->closed) {
						surface->emit(KeyboardLayoutChanged{});
					}
				}
				continue;
			}
#ifdef LADYBYTE_XINPUT2
			if (event.type == GenericEvent) {
				auto& cookie = event.xcookie;
				if (cookie.extension == xi && XGetEventData(display, &cookie)) {
					if (cookie.evtype == XI_HierarchyChanged) {
						const auto& change = *static_cast<XIHierarchyEvent*>(cookie.data);
						for (int i = 0; i < change.num_info; ++i) {
							const auto& info = change.info[i];
							if (info.flags & (XISlaveRemoved | XIDeviceDisabled)) {
								retireTouchDevice(info.deviceid);
							}
						}
					} else if (cookie.evtype == XI_DeviceChanged) {
						const auto& change = *static_cast<XIDeviceChangedEvent*>(cookie.data);
						if (auto id = touchDevice(change.deviceid, false)) {
							publish(DeviceChanged{DeviceType::Touch}, id);
						}
					} else if (cookie.evtype >= XI_TouchBegin && cookie.evtype <= XI_TouchEnd) {
						const auto& touch = *static_cast<XIDeviceEvent*>(cookie.data);
						auto it = windows.find(touch.event);
						if (it != windows.end() && !it->second->closed &&
						    it->second->accepts(touch.serial)) {
							it->second->touch(cookie.evtype, touch);
						}
					}
					XFreeEventData(display, &cookie);
				}
				continue;
			}
#endif
			const auto id =
			    event.type == DestroyNotify ? event.xdestroywindow.window : event.xany.window;
			auto it = windows.find(id);
			if (it == windows.end() || !it->second->accepts(event.xany.serial)) {
				continue;
			}
			auto& surface = *it->second;
			if (event.type == DestroyNotify) {
				surface.window = 0;
				windows.erase(it);
			} else if (!surface.closed) {
				if (event.type == ClientMessage && event.xclient.message_type == protocols &&
				    static_cast<Atom>(event.xclient.data.l[0]) == remove) {
					surface.closed = !surface.requestClose();
				} else {
					surface.translate(event);
				}
			}
		}
		return !lost;
	}

	std::unique_ptr<LinuxConnection> connectX11() {
		auto connection = std::make_unique<XConnection>();
		if (!connection->initialize()) {
			return {};
		}
		return connection;
	}

	Owned createX11(LinuxConnection& state, const WindowConfig& config) {
		auto& connection = static_cast<XConnection&>(state);
		if (!connection.checkConnection()) {
			return {};
		}
		auto surface = std::make_unique<XSurface>(connection);
		auto* display = connection.display;
		surface->born = NextRequest(display);
		auto window = XCreateSimpleWindow(display,
		                                  DefaultRootWindow(display),
		                                  0,
		                                  0,
		                                  config.width,
		                                  config.height,
		                                  0,
		                                  0,
		                                  BlackPixel(display, DefaultScreen(display)));
		if (!window) {
			return {};
		}
		surface->window = window;
		connection.windows.emplace(window, surface.get());
		XSelectInput(display,
		             window,
		             ExposureMask | StructureNotifyMask | KeyPressMask | KeyReleaseMask |
		                 FocusChangeMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask |
		                 EnterWindowMask | LeaveWindowMask | PropertyChangeMask |
		                 VisibilityChangeMask);
#ifdef LADYBYTE_XINPUT2
		surface->enableTouch();
#endif
		if (connection.inputMethod) {
			surface->ic = XCreateIC(connection.inputMethod,
			                        XNInputStyle,
			                        XIMPreeditNothing | XIMStatusNothing,
			                        XNClientWindow,
			                        window,
			                        XNFocusWindow,
			                        window,
			                        nullptr);
		}
		XSetWMProtocols(display, window, &connection.remove, 1);
		XStoreName(display, window, config.title.c_str());
		XChangeProperty(display,
		                window,
		                connection.wmName,
		                connection.utf8,
		                8,
		                PropModeReplace,
		                reinterpret_cast<const unsigned char*>(config.title.data()),
		                config.title.size());
		XMapWindow(display, window);
		XFlush(display);
		return surface;
	}

}  // namespace ladybyte::platform::detail
