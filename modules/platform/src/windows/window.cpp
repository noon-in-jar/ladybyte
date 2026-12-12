#include "surface.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace ladybyte::app::detail {

	struct Win32Surface final : Surface {
		Win32Surface() : Surface(WindowBackend::Win32) {
		}
		HWND handle = nullptr;
		~Win32Surface() override {
			if (handle)
				DestroyWindow(handle);
		}

		static LRESULT CALLBACK procedure(HWND hwnd, UINT message, WPARAM w,
										  LPARAM l) {
			if (message == WM_NCCREATE) {
				auto *create = reinterpret_cast<CREATESTRUCTW *>(l);
				SetWindowLongPtrW(
					hwnd, GWLP_USERDATA,
					reinterpret_cast<LONG_PTR>(create->lpCreateParams));
			} else if (message == WM_NCDESTROY) {
				auto *self = reinterpret_cast<Win32Surface *>(
					GetWindowLongPtrW(hwnd, GWLP_USERDATA));
				if (self)
					self->handle = nullptr;
			}
			return DefWindowProcW(hwnd, message, w, l);
		}

		bool poll() override {
			MSG message;
			while (handle && PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
				if (message.message == WM_QUIT) {
					PostQuitMessage(static_cast<int>(message.wParam));
					return false;
				}
				TranslateMessage(&message);
				DispatchMessageW(&message);
			}
			return handle != nullptr;
		}
	};

	Owned createNative(const WindowConfig &config) {
		if (config.backend != WindowBackend::Automatic &&
			config.backend != WindowBackend::Win32)
			return {};
		auto	  instance = GetModuleHandleW(nullptr);
		WNDCLASSW cls{};
		cls.hInstance	  = instance;
		cls.lpszClassName = L"LadyByte.App.Window";
		cls.lpfnWndProc	  = Win32Surface::procedure;
		cls.hCursor		  = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
		cls.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
		if (!RegisterClassW(&cls) &&
			GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
			return {};

		int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
										config.title.c_str(), -1, nullptr, 0);
		if (!count)
			return {};
		std::wstring title(count, L'\0');
		if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
								 config.title.c_str(), -1, title.data(), count))
			return {};
		constexpr DWORD style = WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
		RECT			rect{0, 0, config.width, config.height};
		if (!AdjustWindowRect(&rect, style, FALSE))
			return {};
		auto surface	= std::make_unique<Win32Surface>();
		surface->handle = CreateWindowExW(
			0, cls.lpszClassName, title.c_str(), style, CW_USEDEFAULT,
			CW_USEDEFAULT, rect.right - rect.left, rect.bottom - rect.top,
			nullptr, nullptr, instance, surface.get());
		if (!surface->handle)
			return {};
		ShowWindow(surface->handle, SW_SHOW);
		return surface;
	}

} // namespace ladybyte::app::detail
