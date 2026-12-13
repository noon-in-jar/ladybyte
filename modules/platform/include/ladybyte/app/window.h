/// @file
/// @brief Window creation and backend capabilities.
#pragma once

#include <ladybyte/core/events.h>
#include <memory>
#include <string>

namespace ladybyte::app {

	/// @brief Automatic selects the host backend, preferring Wayland over X11.
	enum class WindowBackend {
		Automatic,
		Win32,
		Cocoa,
		Wayland,
		X11,
		Android,
		UIKit,
		Web,
		Headless
	};

	/// @brief Initial settings for a desktop window or hosted
	/// surface.
	struct WindowConfig {
		/// UTF-8 desktop or browser title.
		std::string title = "LadyByte";
		/// Client width in desktop units or canvas pixels.
		int width = 800;
		/// Client height. Mobile hosts determine both dimensions.
		int height = 600;
		/// Explicit selection disables fallback.
		WindowBackend backend{};
		/// Android ANativeWindow* or bridged iOS UIWindowScene*.
		void *host = nullptr;
		/// CSS selector for an existing browser canvas.
		std::string canvas = "#canvas";
		/// Optional exclusive NativeActivity integration, supplied at creation.
		void *activity = nullptr;
		/// Request relative mouse counts in addition to absolute motion.
		bool rawMouse = false;
		/// Browser actions requested inside the next pointer-down callback.
		bool fullscreenOnPress	= false;
		bool lockPointerOnPress = false;
	};

	/// @brief Features implemented by a backend or available on a live window.
	struct PlatformCapabilities {
		bool native{}, blockingWait{}, hostControlled{}, closeCancellation{},
			keyboard{}, pointer{}, touch{}, text{}, composition{}, scale{},
			rawMouse{}, gestureActions{};
	};
	/// @brief Query compiled support. Automatic and unavailable backends return
	/// empty capabilities. Use Application::features() for live support.
	PlatformCapabilities capabilities(WindowBackend backend);

	namespace detail {
		struct Surface;
	}

	/// @brief Owns a window. Create, poll and destroy on the main thread.
	class Window final {
	  public:
		/// @brief Construct a closed window on the main thread.
		Window();
		/// @brief Release any remaining native surface on the main thread.
		~Window();
		/// @brief Native window ownership cannot be copied.
		Window(const Window &) = delete;
		/// @brief Window handles cannot be reassigned.
		Window &operator=(const Window &) = delete;

		/// @brief Create or attach to a surface. An existing window is left
		/// unchanged.
		/// @param config Settings copied or consumed during this call.
		/// @return False for invalid settings, an occupied window or
		/// unavailable backend.
		[[nodiscard]] bool open(const WindowConfig &config = {});

		/// @brief Pump pending desktop events. Hosted platforms use their own
		/// event loop.
		/// @return False when closed, disconnected or asked to close.
		[[nodiscard]] bool poll();

		/// @brief Release the surface. Safe to repeat. Call before mobile host
		/// teardown.
		void close() noexcept;

		/// @brief Identify the active backend, or Automatic when closed.
		[[nodiscard]] WindowBackend backend() const noexcept;

	  private:
		friend class Application;
		/// @brief Open a window and bind its native callbacks to the
		/// application queue.
		bool attach(const WindowConfig &, core::EventQueue &, core::WindowId);
		std::unique_ptr<detail::Surface> surface_;
	};

} // namespace ladybyte::app
