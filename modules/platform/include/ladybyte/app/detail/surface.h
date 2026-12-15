/// @file
/// @brief Private native surface, wait and frame scheduling interfaces.
#pragma once
#include <ladybyte/core/types.h>
#include <ladybyte/app/window.h>
#include <functional>
#include <span>

namespace ladybyte::app::detail {

	/// @brief Own backend resources for one window on the UI thread.
	struct Surface {
		/// @brief Record the selected backend for the surface lifetime.
		explicit Surface(WindowBackend type) : backend(type) {
		}
		/// @brief Release native resources after detaching from the sink.
		virtual ~Surface() = default;
		/// @brief Drain pending events without blocking. False retires the
		/// surface.
		virtual bool poll() = 0;
		virtual bool perform(WindowAction) {
			return false;
		}
		/// @brief Consume a validated, tightly packed frame without retaining
		/// caller memory.
		virtual Presentation present(PixelBuffer) {
			return Presentation::unsupported;
		}
		/// @brief Borrow headless storage when available.
		virtual PixelBuffer framebuffer() const {
			return {};
		}
		/// @brief Non-owning listener for repaint requests.
		std::weak_ptr<std::function<void()>> redraw;
		/// @brief Deliver a repaint request to a live listener.
		void requestRedraw() {
			if (auto fn = redraw.lock())
				(*fn)();
		}
		const WindowBackend	 backend;
		EventQueue			*sink{};
		WindowId			 id{};
		std::optional<Point> previous;
		bool				 closeRequested{};
		/// @brief Publish an owned payload tagged with this window and source
		/// device.
		void emit(Payload payload, DeviceId device = 0) {
			if (sink)
				sink->publish({std::move(payload), {id, device}});
		}
		/// @brief Queue at most one close request. True defers native
		/// destruction.
		bool requestClose() {
			if (!sink)
				return false;
			if (!closeRequested)
				emit(WindowCloseRequested{});
			closeRequested = true;
			return true;
		}
		/// @brief Compute movement from the last position in logical content
		/// units.
		void motion(Point point, DeviceId device = 1) {
			auto last = previous.value_or(point);
			previous  = point;
			emit(MouseMoved{point, {point.x - last.x, point.y - last.y}},
				 device);
		}
		/// @brief Report features currently usable by this surface.
		virtual PlatformCapabilities features() const {
			return capabilities(backend);
		}
		/// @brief Return whether a native or simulated surface exists.
		virtual bool available() const {
			return true;
		}
		/// @brief Install optional listeners once the application sink is
		/// bound.
		virtual void attached() {
		}
		/// @brief Request keyboard visibility. Unsupported implementations
		/// return false.
		virtual bool keyboardVisible(bool) {
			return false;
		}
		/// @brief Return the next absolute pump deadline or the maximum
		/// duration.
		virtual Nanoseconds deadline() const {
			return Nanoseconds::max();
		}
		/// @brief Return a pollable descriptor or minus one if unavailable.
		virtual int descriptor() const {
			return -1;
		}
		/// @brief Prepare descriptor polling and return the desired readiness
		/// mask.
		virtual short prepare() {
			return 0;
		}
		/// @brief Complete or cancel a prepared read using the returned
		/// readiness mask.
		virtual bool finish(short) {
			return false;
		}
	};

	/// @brief Own a host callback registration until shutdown.
	struct FrameDriver {
		/// @brief Cancel future host callbacks.
		virtual ~FrameDriver() = default;
	};
	/// @brief Register a host callback that returns false to stop. Null
	/// indicates unsupported scheduling.
	std::unique_ptr<FrameDriver> schedule(std::function<bool()>);
	/// @brief Combine native readiness and producer notifications.
	struct Waiter : WakeTarget {
		/// @brief Wait for native input, wake or timeout. Return false on
		/// native failure.
		virtual bool wait(Nanoseconds, std::span<Surface *>) = 0;
	};
	/// @brief Create a platform wait bridge or return null if unavailable.
	std::shared_ptr<Waiter> createWaiter();
	/// @brief Simulate a window without a graphical connection.
	struct Headless final : Surface {
		/// @brief Owned bytes of the most recently presented frame.
		std::vector<core::Byte> pixels;
		/// @brief Current view into the owned pixel bytes.
		PixelBuffer frame{};
		/// @brief Copy the submitted rows into headless storage.
		Presentation present(PixelBuffer p) override {
			pixels.assign(p.bytes.begin(), p.bytes.end());
			frame		= p;
			frame.bytes = pixels;
			return Presentation::presented;
		}
		/// @brief Borrow the last copied frame.
		PixelBuffer framebuffer() const override {
			return frame;
		}
		/// @brief Select the headless backend.
		Headless() : Surface(WindowBackend::Headless) {
		}
		/// @brief Remain open until explicitly closed by the application.
		bool poll() override {
			return true;
		}
	};

	using Owned = std::unique_ptr<Surface>;
	/// @brief Open the target system's native surface or return null.
	Owned createNative(const WindowConfig &);
	/// @brief Connect to a Wayland compositor and create an xdg-shell surface.
	Owned createWayland(const WindowConfig &);
	/// @brief Open an X display and create a managed window.
	Owned createX11(const WindowConfig &);

} // namespace ladybyte::app::detail
