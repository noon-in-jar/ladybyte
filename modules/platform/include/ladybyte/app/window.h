#pragma once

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
		Web
	};

	/// @brief Initial settings for a fixed-size desktop window or hosted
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
	};

	namespace detail {
		struct Surface;
	}

	/// @brief Owns a window. Create, poll and destroy on the main thread.
	class Window final {
	  public:
		Window();
		~Window();
		Window(const Window &)			  = delete;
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
		std::unique_ptr<detail::Surface> surface_;
	};

} // namespace ladybyte::app
