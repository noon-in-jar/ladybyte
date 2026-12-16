#include <ladybyte/core/time/clock.h>
#include <ladybyte/core/types.h>

#include <detail/keys.h>
#include <detail/surface.h>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <dbt.h>
#include <imm.h>
#include <windows.h>
#include <windowsx.h>

namespace ladybyte::platform::detail {

	struct MessageWaiter final : Waiter {
		HANDLE signal = CreateEventW(nullptr, FALSE, FALSE, nullptr);

		~MessageWaiter() {
			if (signal) {
				CloseHandle(signal);
			}
		}

		void wake() noexcept override {
			SetEvent(signal);
		}

		EventLoopResult wait(Nanoseconds timeout, std::span<LinuxConnection*>) override {
			const auto ms = std::chrono::ceil<core::time::Milliseconds>(timeout).count();
			const auto result = MsgWaitForMultipleObjectsEx(
			    1,
			    &signal,
			    timeout == Nanoseconds::max()
			        ? INFINITE
			        : static_cast<DWORD>(std::min<long long>(ms, INFINITE - 1)),
			    QS_ALLINPUT,
			    MWMO_INPUTAVAILABLE);
			if (result == WAIT_FAILED) {
				return EventLoopResult::Failed;
			}
			return result == WAIT_TIMEOUT ? EventLoopResult::TimedOut : EventLoopResult::Succeeded;
		}
	};

	std::shared_ptr<Waiter> createWaiter() {
		auto w = std::make_shared<MessageWaiter>();
		return w->signal ? w : nullptr;
	}

	static std::string utf8(std::wstring_view text) {
		int size = WideCharToMultiByte(
		    CP_UTF8, 0, text.data(), int(text.size()), nullptr, 0, nullptr, nullptr);
		std::string value(size, '\0');
		WideCharToMultiByte(
		    CP_UTF8, 0, text.data(), int(text.size()), value.data(), size, nullptr, nullptr);
		return value;
	}

	struct Win32Surface final : Surface {
		Win32Surface()
		    : Surface(WindowBackend::Win32) {}

		HWND handle = nullptr;
		unsigned* rawInputUsers{};

		~Win32Surface() override {
			if (rawInputUsers && !--*rawInputUsers) {
				RAWINPUTDEVICE remove{1, 2, RIDEV_REMOVE, nullptr};
				RegisterRawInputDevices(&remove, 1, sizeof(remove));
			}
			if (handle) {
				DestroyWindow(handle);
			}
		}

		WINDOWPLACEMENT placement{sizeof(WINDOWPLACEMENT)};
		LONG_PTR windowedStyle{};
		bool fullscreen{};

		DisplayId observeDisplay(HWND window) {
			std::vector<core::u64> monitors;
			if (!EnumDisplayMonitors(
			        nullptr, nullptr, collectMonitor, reinterpret_cast<LPARAM>(&monitors))) {
				return {};
			}
			return syncDisplays(
			    monitors,
			    reinterpret_cast<uintptr_t>(MonitorFromWindow(window, MONITOR_DEFAULTTONULL)));
		}

		static BOOL CALLBACK collectMonitor(HMONITOR monitor, HDC, LPRECT, LPARAM data) {
			auto& monitors = *reinterpret_cast<std::vector<core::u64>*>(data);
			try {
				monitors.push_back(reinterpret_cast<uintptr_t>(monitor));
				return TRUE;
			} catch (const std::bad_alloc&) {
				return FALSE;
			}
		}

		void observeProperties() {
			const auto style = GetWindowLongPtrW(handle, GWL_STYLE);
			const auto exStyle = GetWindowLongPtrW(handle, GWL_EXSTYLE);
			emit(WindowPropertiesChanged{
			    .visible = IsWindowVisible(handle) != FALSE,
			    .fullscreen = fullscreen,
			    .resizable = (style & WS_THICKFRAME) != 0,
			    .decorated = (style & WS_CAPTION) == WS_CAPTION,
			    .alwaysOnTop = (exStyle & WS_EX_TOPMOST) != 0,
			    .active = GetActiveWindow() == handle,
			    .displayId = observeDisplay(handle),
			});
		}

		bool toggleFullscreen() {
			if (fullscreen) {
				SetWindowLongPtrW(handle, GWL_STYLE, windowedStyle);
				SetWindowPlacement(handle, &placement);
				fullscreen = false;
				SetWindowPos(handle,
				             nullptr,
				             0,
				             0,
				             0,
				             0,
				             SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE |
				                 SWP_FRAMECHANGED);
				return true;
			}
			MONITORINFO monitor{sizeof(MONITORINFO)};
			if (!GetWindowPlacement(handle, &placement) ||
			    !GetMonitorInfoW(MonitorFromWindow(handle, MONITOR_DEFAULTTONEAREST), &monitor)) {
				return false;
			}
			windowedStyle = GetWindowLongPtrW(handle, GWL_STYLE);
			SetWindowLongPtrW(handle, GWL_STYLE, windowedStyle & ~WS_OVERLAPPEDWINDOW);
			const auto& rect = monitor.rcMonitor;
			fullscreen = SetWindowPos(handle,
			                          nullptr,
			                          rect.left,
			                          rect.top,
			                          rect.right - rect.left,
			                          rect.bottom - rect.top,
			                          SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED) != FALSE;
			if (!fullscreen) {
				SetWindowLongPtrW(handle, GWL_STYLE, windowedStyle);
			}
			return fullscreen;
		}

		bool perform(WindowAction action) override {
			switch (action) {
				case WindowAction::show:
					ShowWindow(handle, SW_SHOW);
					break;
				case WindowAction::hide:
					ShowWindow(handle, SW_HIDE);
					break;
				case WindowAction::minimize:
					ShowWindow(handle, SW_MINIMIZE);
					break;
				case WindowAction::maximize:
					ShowWindow(handle, SW_MAXIMIZE);
					break;
				case WindowAction::restore:
					ShowWindow(handle, SW_RESTORE);
					break;
				case WindowAction::activate:
					return SetForegroundWindow(handle) != FALSE;
				case WindowAction::fullscreen:
					if (!toggleFullscreen()) {
						return false;
					}
					break;
				case WindowAction::alwaysOnTop: {
					const auto style = GetWindowLongPtrW(handle, GWL_EXSTYLE);
					if (!SetWindowPos(handle,
					                  (style & WS_EX_TOPMOST) ? HWND_NOTOPMOST : HWND_TOPMOST,
					                  0,
					                  0,
					                  0,
					                  0,
					                  SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE)) {
						return false;
					}
					break;
				}
				case WindowAction::resizable:
				case WindowAction::decorated: {
					if (fullscreen) {
						return false;
					}
					const auto style = GetWindowLongPtrW(handle, GWL_STYLE);
					const LONG_PTR mask =
					    action == WindowAction::resizable ? WS_THICKFRAME : WS_CAPTION;
					SetWindowLongPtrW(
					    handle, GWL_STYLE, (style & mask) == mask ? style & ~mask : style | mask);
					if (!SetWindowPos(handle,
					                  nullptr,
					                  0,
					                  0,
					                  0,
					                  0,
					                  SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE |
					                      SWP_FRAMECHANGED)) {
						return false;
					}
					break;
				}
				case WindowAction::transparent:
					return false;
			}
			observeProperties();
			return true;
		}

		core::f64 scale = 1;
		std::wstring pending;
		bool composing{}, tracking{};

		void attached() override {
			scale = GetDpiForWindow(handle) / 96.;
			emit(WindowScaleChanged{scale});
			if (GetFocus() == handle) {
				emit(WindowFocused{});
			}
			RECT r{};
			GetClientRect(handle, &r);
			resize(r.right, r.bottom);
			observeProperties();
		}

		void resize(int w, int h) {
			emit(WindowResized{int(w / scale), int(h / scale)});
			emit(FramebufferResized{w, h});
		}

		bool translate(HWND hwnd, UINT m, WPARAM w, LPARAM l) {
			Point p{GET_X_LPARAM(l) / scale, GET_Y_LPARAM(l) / scale};
			switch (m) {
				case WM_PAINT:
					if (!redraw.expired()) {
						PAINTSTRUCT ps{};
						BeginPaint(hwnd, &ps);
						EndPaint(hwnd, &ps);
						notifyRedraw();
						return true;
					}
					break;
				case WM_INPUT: {
					if (!rawInputUsers) {
						break;
					}
					RAWINPUT packet{};
					UINT bytes = sizeof(packet);
					if (GetRawInputData(reinterpret_cast<HRAWINPUT>(l),
					                    RID_INPUT,
					                    &packet,
					                    &bytes,
					                    sizeof(RAWINPUTHEADER)) == bytes &&
					    packet.header.dwType == RIM_TYPEMOUSE &&
					    !(packet.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE)) {
						auto& mouse = packet.data.mouse;
						emit(MouseMoved{
						    {}, {core::f64(mouse.lLastX), core::f64(mouse.lLastY)}, true});
					}
					break;
				}
				case WM_CLOSE:
					return requestClose();
				case WM_ACTIVATEAPP:
					if (w) {
						emit(ApplicationActivated{});
					} else {
						emit(ApplicationDeactivated{});
					}
					break;
				case WM_DISPLAYCHANGE:
					observeProperties();
					break;
				case WM_SHOWWINDOW:
					emit(WindowPropertiesChanged{.visible = w != 0});
					break;
				case WM_ACTIVATE:
					emit(WindowPropertiesChanged{.active = LOWORD(w) != WA_INACTIVE});
					break;
				case WM_SETFOCUS:
					emit(WindowFocused{});
					break;
				case WM_KILLFOCUS:
					pending.clear();
					emit(WindowUnfocused{});
					break;
				case WM_CAPTURECHANGED:
					emit(MouseCaptureLost{});
					break;
				case WM_MOVE:
					emit(WindowMoved{int(p.x), int(p.y)});
					emit(WindowPropertiesChanged{.displayId = observeDisplay(hwnd)});
					break;
				case WM_SIZE:
					if (w == SIZE_MINIMIZED) {
						emit(WindowMinimized{});
					} else if (w == SIZE_MAXIMIZED) {
						emit(WindowMaximized{});
					} else {
						emit(WindowRestored{});
					}
					resize(LOWORD(l), HIWORD(l));
					break;
				case WM_DPICHANGED: {
					scale = HIWORD(w) / 96.;
					emit(WindowScaleChanged{scale});
					auto r = reinterpret_cast<RECT*>(l);
					SetWindowPos(hwnd,
					             nullptr,
					             r->left,
					             r->top,
					             r->right - r->left,
					             r->bottom - r->top,
					             SWP_NOZORDER | SWP_NOACTIVATE);
					return true;
				}
				case WM_INPUTLANGCHANGE:
					emit(KeyboardLayoutChanged{});
					break;
				case WM_KEYDOWN:
				case WM_KEYUP:
				case WM_SYSKEYDOWN:
				case WM_SYSKEYUP: {
					unsigned code = (l >> 16) & 511, logical = unsigned(w);
					unsigned mods = (GetKeyState(VK_SHIFT) < 0) |
					                ((GetKeyState(VK_CONTROL) < 0) << 1) |
					                ((GetKeyState(VK_MENU) < 0) << 2);
					if (m == WM_KEYUP || m == WM_SYSKEYUP) {
						emit(KeyReleased{scanPosition(code), logical, mods});
					} else if (l & (1u << 30)) {
						emit(KeyRepeated{scanPosition(code), logical, mods});
					} else {
						emit(KeyPressed{scanPosition(code), logical, mods});
					}
					break;
				}
				case WM_CHAR:
					if (w < 32) {
						break;
					}
					pending += wchar_t(w);
					if (w >= 0xd800 && w <= 0xdbff && pending.size() == 1) {
						return true;
					}
					emit(TextInput{utf8(pending)});
					pending.clear();
					return true;
				case WM_IME_STARTCOMPOSITION:
					composing = true;
					emit(TextCompositionStarted{});
					break;
				case WM_IME_COMPOSITION: {
					auto im = ImmGetContext(hwnd);
					if (im) {
						if (l & GCS_COMPSTR) {
							auto n = ImmGetCompositionStringW(im, GCS_COMPSTR, nullptr, 0);
							if (n >= 0) {
								std::wstring str(n / sizeof(wchar_t), 0);
								if (ImmGetCompositionStringW(im, GCS_COMPSTR, str.data(), n) >= 0) {
									emit(TextCompositionUpdated{utf8(str)});
								}
							}
						}
						if (l & GCS_RESULTSTR) {
							emit(TextCompositionEnded{});
							composing = false;
						}
						ImmReleaseContext(hwnd, im);
					}
					break;
				}
				case WM_IME_ENDCOMPOSITION:
					if (composing) {
						emit(TextCompositionCancelled{});
					}
					composing = false;
					break;
				case WM_MOUSEMOVE:
					if (!tracking) {
						TRACKMOUSEEVENT t{sizeof(t), TME_LEAVE, hwnd, 0};
						tracking = TrackMouseEvent(&t);
						emit(MouseEntered{});
					}
					motion(p);
					break;
				case WM_MOUSELEAVE:
					tracking = false;
					previous.reset();
					emit(MouseLeft{});
					break;
				case WM_LBUTTONDOWN:
				case WM_MBUTTONDOWN:
				case WM_RBUTTONDOWN:
					SetCapture(hwnd);
					emit(MouseButtonPressed{m == WM_LBUTTONDOWN   ? Button::Left
					                        : m == WM_MBUTTONDOWN ? Button::Middle
					                                              : Button::Right,
					                        p});
					break;
				case WM_LBUTTONUP:
				case WM_MBUTTONUP:
				case WM_RBUTTONUP:
					emit(MouseButtonReleased{m == WM_LBUTTONUP   ? Button::Left
					                         : m == WM_MBUTTONUP ? Button::Middle
					                                             : Button::Right,
					                         p});
					if (!(w & (MK_LBUTTON | MK_RBUTTON | MK_MBUTTON))) {
						ReleaseCapture();
					}
					break;
				case WM_MOUSEWHEEL:
				case WM_MOUSEHWHEEL: {
					core::f64 d = GET_WHEEL_DELTA_WPARAM(w) / 120.;
					emit(MouseScrolled{m == WM_MOUSEWHEEL ? Point{0, -d} : Point{d, 0}});
					return true;
				}
			}
			return false;
		}

		static LRESULT CALLBACK procedure(HWND hwnd, UINT message, WPARAM w, LPARAM l) {
			if (message == WM_NCCREATE) {
				auto* create = reinterpret_cast<CREATESTRUCTW*>(l);
				SetWindowLongPtrW(
				    hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
			} else if (message == WM_NCDESTROY) {
				auto* self =
				    reinterpret_cast<Win32Surface*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
				SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
				if (self) {
					self->handle = nullptr;
				}
			}
			if (auto self = reinterpret_cast<Win32Surface*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
			    self && self->sink && self->translate(hwnd, message, w, l)) {
				return 0;
			}
			return DefWindowProcW(hwnd, message, w, l);
		}

		Presentation present(PixelBuffer p) override {
			if (!handle || IsIconic(handle)) {
				return Presentation::unavailable;
			}
			BITMAPINFO info{};
			auto& h = info.bmiHeader;
			h.biSize = sizeof h;
			h.biWidth = p.width;
			h.biHeight = -p.height;
			h.biPlanes = 1;
			h.biBitCount = 32;
			auto dc = GetDC(handle);
			if (!dc) {
				return Presentation::failed;
			}
			auto rows = SetDIBitsToDevice(dc,
			                              0,
			                              0,
			                              p.width,
			                              p.height,
			                              0,
			                              0,
			                              0,
			                              p.height,
			                              p.bytes.data(),
			                              &info,
			                              DIB_RGB_COLORS);
			ReleaseDC(handle, dc);
			return rows == p.height ? Presentation::presented : Presentation::failed;
		}

		bool maintain() override {
			return handle != nullptr;
		}
	};

	std::shared_ptr<void> installDisplayNotifications(std::function<void()> onChange,
	                                                  bool& observerAvailable) {
		observerAvailable = false;

		struct Observer {
			HWND handle{};
			HINSTANCE instance{GetModuleHandleW(nullptr)};
			bool ownsClass{};
			std::function<void()> callback;

			~Observer() {
				if (handle) {
					DestroyWindow(handle);
				}
				if (ownsClass) {
					UnregisterClassW(L"LadyByte.Display.Observer", instance);
				}
			}

			static LRESULT CALLBACK procedure(HWND hwnd,
			                                  UINT message,
			                                  WPARAM w,
			                                  LPARAM l) noexcept {
				auto* self = reinterpret_cast<Observer*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
				if (message == WM_NCCREATE) {
					auto* create = reinterpret_cast<CREATESTRUCTW*>(l);
					self = static_cast<Observer*>(create->lpCreateParams);
					SetLastError(ERROR_SUCCESS);
					if (!SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self)) &&
					    GetLastError() != ERROR_SUCCESS) {
						return FALSE;
					}
				}
				if (self && (message == WM_DISPLAYCHANGE ||
				             (message == WM_DEVICECHANGE && w == DBT_DEVNODES_CHANGED))) {
					try {
						if (self->callback) {
							self->callback();
						}
					} catch (...) {
					}
				}
				if (message == WM_NCDESTROY) {
					SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
				}
				return DefWindowProcW(hwnd, message, w, l);
			}
		};

		try {
			auto observer = std::make_shared<Observer>();
			observer->callback = std::move(onChange);
			WNDCLASSEXW cls{sizeof(WNDCLASSEXW)};
			cls.hInstance = observer->instance;
			cls.lpszClassName = L"LadyByte.Display.Observer";
			cls.lpfnWndProc = Observer::procedure;
			if (RegisterClassExW(&cls)) {
				observer->ownsClass = true;
			} else {
				if (GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
					return {};
				}
				WNDCLASSEXW existing{sizeof(WNDCLASSEXW)};
				if (!GetClassInfoExW(observer->instance, cls.lpszClassName, &existing) ||
				    existing.lpfnWndProc != Observer::procedure) {
					return {};
				}
			}
			observer->handle = CreateWindowExW(0,
			                                   cls.lpszClassName,
			                                   L"",
			                                   0,
			                                   0,
			                                   0,
			                                   0,
			                                   0,
			                                   nullptr,
			                                   nullptr,
			                                   observer->instance,
			                                   observer.get());
			if (!observer->handle) {
				return {};
			}
			observerAvailable = true;
			return observer;
		} catch (...) {
			return {};
		}
	}

	bool pollDesktop() {
		MSG message;
		while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
			if (message.message == WM_QUIT) {
				return true;
			}
			TranslateMessage(&message);
			DispatchMessageW(&message);
		}
		return false;
	}

	namespace {
		constexpr wchar_t windowClass[] = L"LadyByte.App.Window";
	}

	bool initializeBackend() noexcept {
		auto instance = GetModuleHandleW(nullptr);
		WNDCLASSW cls{};
		cls.hInstance = instance;
		cls.lpszClassName = windowClass;
		cls.lpfnWndProc = Win32Surface::procedure;
		cls.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
		cls.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
		return RegisterClassW(&cls) != 0;
	}

	void shutdownBackend() noexcept {
		UnregisterClassW(windowClass, GetModuleHandleW(nullptr));
	}

	Owned createNative(const WindowConfig& config, unsigned& rawInputUsers) {
		if (config.backend != WindowBackend::Automatic && config.backend != WindowBackend::Win32) {
			return {};
		}
		auto instance = GetModuleHandleW(nullptr);

		int count = MultiByteToWideChar(
		    CP_UTF8, MB_ERR_INVALID_CHARS, config.title.c_str(), -1, nullptr, 0);
		if (!count) {
			return {};
		}
		std::wstring title(count, L'\0');
		if (!MultiByteToWideChar(
		        CP_UTF8, MB_ERR_INVALID_CHARS, config.title.c_str(), -1, title.data(), count)) {
			return {};
		}
		constexpr DWORD style = WS_OVERLAPPEDWINDOW;
		RECT rect{0, 0, config.width, config.height};
		if (!AdjustWindowRect(&rect, style, FALSE)) {
			return {};
		}
		auto surface = std::make_unique<Win32Surface>();
		surface->handle = CreateWindowExW(0,
		                                  windowClass,
		                                  title.c_str(),
		                                  style,
		                                  CW_USEDEFAULT,
		                                  CW_USEDEFAULT,
		                                  rect.right - rect.left,
		                                  rect.bottom - rect.top,
		                                  nullptr,
		                                  nullptr,
		                                  instance,
		                                  surface.get());
		if (!surface->handle) {
			return {};
		}
		if (config.rawMouse) {
			RAWINPUTDEVICE mouse{1, 2, 0, nullptr};
			if (!RegisterRawInputDevices(&mouse, 1, sizeof(mouse))) {
				return {};
			}
			surface->rawInputUsers = &rawInputUsers;
			++rawInputUsers;
		}
		ShowWindow(surface->handle, SW_SHOW);
		return surface;
	}

}  // namespace ladybyte::platform::detail
