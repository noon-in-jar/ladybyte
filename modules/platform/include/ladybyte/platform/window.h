/// @file
/// @brief Window creation and backend capabilities.
#pragma once
#include <ladybyte/core/types.h>
#include <ladybyte/graphics/pixel_buffer.h>
#include <ladybyte/platform/context.h>
#include <ladybyte/platform/events.h>

#include <bit>
#include <functional>
#include <memory>
#include <span>
#include <string>

/// @brief Native window and software presentation services.
namespace ladybyte::platform {
	/// @brief Four-byte pixel encodings accepted by Window::present().
	enum class PixelFormat {
		/// @brief Native-endian 0xAARRGGBB words with premultiplied color
		/// channels.
		argb32Premultiplied,
		/// @brief Red, green, blue and straight alpha bytes in memory order.
		rgba8
	};

	/// @brief Outcome of submitting one frame to a window.
	enum class Presentation {
		/// @brief The backend accepted the frame.
		presented,
		/// @brief The window or drawable is currently unavailable.
		unavailable,
		/// @brief The backend cannot present this format or surface.
		unsupported,
		/// @brief The buffer layout or dimensions are invalid.
		invalid,
		/// @brief All submission slots are in use. Retry on redraw.
		busy,
		/// @brief The backend failed to submit the frame.
		failed
	};

	/// Native-endian premultiplied 0xAARRGGBB or straight RGBA bytes, top row
	/// first.
	struct PixelBuffer {
		/// @brief Pixels per row.
		int width{};
		/// @brief Number of rows.
		int height{};
		/// @brief Byte distance between row starts.
		int stride{};
		/// @brief Borrowed rows including padding after the final row.
		core::ByteView bytes;
		/// @brief Channel encoding shared by all pixels.
		PixelFormat format{};

		/// @brief Borrow the same bytes and stride as a top-left graphics view.
		/// @note The view retains final-row padding and uses the caller's
		/// storage. Its lifetime and invalidation rules are the same as those
		/// of this frame's bytes. The presentation encoding leaves color space
		/// unspecified.
		/// @pre valid() is true.
		/// @return A Graphics view borrowing the original frame storage.
		[[nodiscard]] graphics::PixelBuffer pixel_buffer() const noexcept {
			const auto packed = format == PixelFormat::argb32Premultiplied;
			const auto storage =
			    packed ? (std::endian::native == std::endian::little ? graphics::PixelFormat::BGRA8
				                                                     : graphics::PixelFormat::ARGB8)
				       : graphics::PixelFormat::RGBA8;
			return {{static_cast<std::uint32_t>(width),
			         static_cast<std::uint32_t>(height),
			         static_cast<std::size_t>(stride),
			         storage,
			         graphics::ColorSpace::Unknown,
			         packed ? graphics::AlphaMode::Premultiplied : graphics::AlphaMode::Straight,
			         graphics::Origin::TopLeft},
			        bytes};
		}

		/// @brief Check format, row size, capacity and positive dimensions up
		/// to 32767 per axis. The full padded buffer must fit within 256 MiB.
		/// @return True when the view satisfies the presentation layout limits.
		bool valid() const noexcept {
			return (format == PixelFormat::argb32Premultiplied || format == PixelFormat::rgba8) &&
			       width > 0 && height > 0 && width <= 32767 && height <= 32767 && stride > 0 &&
			       stride <= 268435456 / height && bytes.size() >= core::Size(stride) * height &&
			       pixel_buffer().validate() == graphics::PixelBufferError::Valid;
		}
	};

	/// @brief Native window backend selection.
	enum class WindowBackend {
		/// @brief Choose the host backend at runtime.
		Auto = 0,
		/// @brief Compatibility spelling of Auto.
		Automatic = Auto,
		/// @brief Windows desktop window.
		Win32,
		/// @brief macOS AppKit window.
		Cocoa,
		/// @brief Wayland xdg-shell surface.
		Wayland,
		/// @brief Xlib window on an X display.
		X11,
		/// @brief Android native window.
		Android,
		/// @brief UIKit window in an iOS scene.
		UIKit,
		/// @brief Browser canvas selected by WindowConfig::canvas.
		Web,
		/// @brief In-memory surface without a display connection.
		Headless
	};

	/// @brief Runtime window commands. Support depends on the native host.
	enum class WindowAction {
		/// @brief Show the window.
		show,
		/// @brief Hide the window.
		hide,
		/// @brief Request a fullscreen transition.
		fullscreen,
		/// @brief Toggle native resizing where supported.
		resizable,
		/// @brief Toggle native window decorations where supported.
		decorated,
		/// @brief Request a change to the topmost window level.
		alwaysOnTop,
		/// @brief Request a change to native window transparency.
		transparent,
		/// @brief Request that the native host minimize the window.
		minimize,
		/// @brief Request that the native host maximize the window.
		maximize,
		/// @brief Request restoration from a minimized or maximized state.
		restore,
		/// @brief Request foreground activation.
		activate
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
		WindowBackend backend = WindowBackend::Auto;
		/// Android ANativeWindow* or bridged iOS UIWindowScene*.
		void* host = nullptr;
		/// CSS selector for an existing browser canvas.
		std::string canvas = "#canvas";
		/// Optional exclusive NativeActivity integration, supplied at creation.
		void* activity = nullptr;
		/// Request relative mouse counts in addition to absolute motion.
		bool rawMouse = false;
		/// Browser actions requested inside the next pointer-down callback.
		bool fullscreenOnPress = false;
		/// @brief Request browser pointer lock on the next pointer press.
		bool lockPointerOnPress = false;
	};

	/// @brief Features implemented by a backend or available on a live window.
	struct PlatformCapabilities {
		/// @brief Uses a native host surface.
		bool native{};
		/// @brief Supports interruptible event waits.
		bool blockingWait{};
		/// @brief Host supplies the frame loop.
		bool hostControlled{};
		/// @brief A close request can be vetoed.
		bool closeCancellation{};
		/// @brief Reports key transitions.
		bool keyboard{};
		/// @brief Reports mouse or pointer input.
		bool pointer{};
		/// @brief Tracks touch contacts.
		bool touch{};
		/// @brief Reports committed text.
		bool text{};
		/// @brief Reports text composition changes.
		bool composition{};
		/// @brief Reports changes to display scale.
		bool scale{};
		/// @brief Supports relative mouse counts.
		bool rawMouse{};
		/// @brief Can request browser actions during a user gesture.
		bool gestureActions{};
	};

	/// @brief Query compiled support. Automatic and unavailable backends return
	/// empty capabilities. Use Window::features() for live support.
	/// @param backend Explicit backend to inspect.
	/// @return Feature flags for the compiled backend.
	PlatformCapabilities capabilities(WindowBackend backend);

	namespace detail {
		struct Surface;
	}

	/// @brief Last dispatched logical geometry, framebuffer pixels and window
	/// flags.
	struct WindowState {
		/// @brief Logical client width.
		int width{};
		/// @brief Logical client height.
		int height{};
		/// @brief Framebuffer width in pixels.
		int pixelWidth{};
		/// @brief Framebuffer height in pixels.
		int pixelHeight{};
		/// @brief Horizontal window position.
		int x{};
		/// @brief Vertical window position.
		int y{};
		/// @brief Reported framebuffer pixels per logical unit.
		core::f64 scale{1};
		/// @brief Window has input focus.
		bool focused{};
		/// @brief A presentation surface exists.
		bool surface{};
		/// @brief Window is minimized.
		bool minimized{};
		/// @brief Window is maximized.
		bool maximized{};

		/// @brief Application foreground state, initially true.
		bool foreground = true;
		/// @brief Last reported fullscreen state.
		bool fullscreen{};
		/// @brief Whether native resizing is enabled. Initially inferred for
		/// desktop backends.
		bool resizable{};
		/// @brief Whether native decorations are enabled. Initially inferred
		/// for desktop backends.
		bool decorated{};
		/// @brief Last reported occlusion state.
		bool occluded{};
		/// @brief Last reported topmost state.
		bool alwaysOnTop{};
		/// @brief Last reported transparency state.
		bool transparent{};
		/// @brief Last reported native visibility before foreground and
		/// minimization checks.
		bool visible{};
		/// @brief Pointer is inside the client area according to enter and
		/// leave events.
		bool hovered{};
		/// @brief Last reported window activation, also updated by focus
		/// transitions.
		bool active{};
		/// @brief Last reported modality.
		bool modal{};
		/// @brief A consumed close request is awaiting a decision.
		bool closeRequested{};
		/// @brief Framebuffer pixels per horizontal logical unit.
		core::f64 scaleX{1};
		/// @brief Framebuffer pixels per vertical logical unit.
		core::f64 scaleY{1};
		/// @brief Last reported display identity, zero when unknown.
		DisplayId displayId{};
		/// @brief Last reported safe-area insets in logical units.
		Insets safeArea{};
		/// @brief Increments each time a surface becomes available for this
		/// window.
		core::u64 surfaceGeneration{};
		/// @brief Surface identity from the last consumed lifecycle event.
		SurfaceId surfaceIdentity{};

		/// @brief Apply one already-routed window event to this snapshot.
		/// @param event Event whose window identity was resolved by the caller.
		void apply(const Event& event) noexcept;

		/// @return The current value of the focused flag.
		bool is_focused() const noexcept {
			return focused;
		}

		/// @return The current value of the surface flag.
		bool is_surface_available() const noexcept {
			return surface;
		}

		/// @return The current value of the minimized flag.
		bool is_minimized() const noexcept {
			return minimized;
		}

		/// @return The current value of the maximized flag.
		bool is_maximized() const noexcept {
			return maximized;
		}

		/// @return True when visible, in the foreground and outside the
		/// minimized state.
		bool is_visible() const noexcept {
			return visible && foreground && !minimized;
		}

		/// @return The current value of the fullscreen flag.
		bool is_fullscreen() const noexcept {
			return fullscreen;
		}

		/// @return The current value of the resizable flag.
		bool is_resizable() const noexcept {
			return resizable;
		}

		/// @brief Compatibility spelling of is_resizable().
		/// @return The current value of the resizable flag.
		bool is_resizeable() const noexcept {
			return is_resizable();
		}

		/// @return The current value of the decorated flag.
		bool is_decorated() const noexcept {
			return decorated;
		}

		/// @return The current value of the occluded flag.
		bool is_occluded() const noexcept {
			return occluded;
		}

		/// @return The current value of the alwaysOnTop flag.
		bool is_always_on_top() const noexcept {
			return alwaysOnTop;
		}

		/// @brief Compatibility spelling of is_always_on_top().
		/// @return The current value of the alwaysOnTop flag.
		bool is_alwaysOnTop() const noexcept {
			return is_always_on_top();
		}

		/// @return The current value of the hovered flag.
		bool is_hovered() const noexcept {
			return hovered;
		}

		/// @return The current value of the active flag.
		bool is_active() const noexcept {
			return active;
		}

		/// @return The current value of the modal flag.
		bool is_modal() const noexcept {
			return modal;
		}

		/// @return The current value of the closeRequested flag.
		bool is_close_requested() const noexcept {
			return closeRequested;
		}

		/// @return The current value of the transparent flag.
		bool is_transparent() const noexcept {
			return transparent;
		}

	private:
		// Retain the last seen identity after retirement to reject delayed
		// events.
		SurfaceId lastSurface_{};
	};

	/// @brief Owns a window. Create, poll and destroy on the main thread.
	class Window final {
	public:
		/// @brief Construct a closed window on the main thread.
		/// @param context Borrowed platform session that outlives the window.
		explicit Window(Context& context);
		/// @brief Submit a top-down frame. The caller may reuse the storage
		/// after return.
		/// @param frame Borrowed top-down pixel data.
		/// @return The validation or backend submission result.
		Presentation present(PixelBuffer frame);
		/// @brief Invoke the registered redraw callback synchronously, if
		/// present.
		void requestRedraw();
		/// @brief Request a native change on the UI thread.
		/// @return True when the backend accepted the command.
		/// @param action Command to send to the current backend.
		bool perform(WindowAction action);

		/// @brief Show the window.
		/// @return Whether the backend accepted the command.
		bool show() {
			return perform(WindowAction::show);
		}

		/// @brief Hide the window.
		/// @return Whether the backend accepted the command.
		bool hide() {
			return perform(WindowAction::hide);
		}

		/// @brief Request a fullscreen transition.
		/// @return Whether the backend accepted the command.
		bool fullscreen() {
			return perform(WindowAction::fullscreen);
		}

		/// @brief Toggle native resizing where supported.
		/// @return Whether the backend accepted the command.
		bool resizable() {
			return perform(WindowAction::resizable);
		}

		/// @brief Toggle native window decorations where supported.
		/// @return Whether the backend accepted the command.
		bool decorated() {
			return perform(WindowAction::decorated);
		}

		/// @brief Request a change to the topmost window level.
		/// @return Whether the backend accepted the command.
		bool alwaysOnTop() {
			return perform(WindowAction::alwaysOnTop);
		}

		/// @brief Request a change to native window transparency.
		/// @return Whether the backend accepted the command.
		bool transparent() {
			return perform(WindowAction::transparent);
		}

		/// @brief Request that the native host minimize the window.
		/// @return Whether the backend accepted the command.
		bool minimize() {
			return perform(WindowAction::minimize);
		}

		/// @brief Request that the native host maximize the window.
		/// @return Whether the backend accepted the command.
		bool maximize() {
			return perform(WindowAction::maximize);
		}

		/// @brief Request restoration from a minimized or maximized state.
		/// @return Whether the backend accepted the command.
		bool restore() {
			return perform(WindowAction::restore);
		}

		/// @brief Request foreground activation.
		/// @return Whether the backend accepted the command.
		bool activate() {
			return perform(WindowAction::activate);
		}

		/// @brief Borrow the last headless frame until the next presentation or
		/// close.
		/// @return An empty view on other backends or before the first frame.
		PixelBuffer framebuffer() const;
		/// @brief Release any remaining native surface on the main thread.
		~Window();
		/// @brief Native window ownership cannot be copied.
		Window(const Window&) = delete;
		/// @brief Window handles cannot be reassigned.
		Window& operator=(const Window&) = delete;

		/// @brief Create or attach a surface to the Context event stream.
		/// @details Native close requests can be resolved through
		/// resolveCloseRequest() after consuming Context events.
		/// @param config Settings copied or consumed during this call.
		/// @return False for invalid settings, an occupied window or
		/// unavailable backend.
		[[nodiscard]] bool open(const WindowConfig& config = {});

		/// @brief Pump the Context for legacy standalone callers.
		/// @details This helper accepts a pending close on this window when
		/// opened with the Context stream. Use Context::pollEvents() for
		/// explicit close decisions.
		/// @return False when closed, disconnected or asked to close.
		[[nodiscard]] bool poll();

		/// @brief Release the surface. Safe to repeat. Call before mobile host
		/// teardown.
		void close() noexcept;

		/// @brief Identify the active backend, or Automatic when closed.
		/// @return The backend selected by open(), or Automatic when closed.
		[[nodiscard]] WindowBackend backend() const noexcept;

		/// @brief Open with a borrowed event sink and a Platform-assigned
		/// identity.
		/// @pre The queue outlives the open window, including
		/// close/destruction.
		/// @note The owner thread must resolve cancellable close requests.
		/// @param config Settings copied or consumed during this call.
		/// @param sink Borrowed queue receiving native and window lifetime
		/// events.
		/// @return True if the window opened and attached to the queue.
		[[nodiscard]] bool open(const WindowConfig& config, EventQueue& sink);
		/// @brief Query currently available features.
		/// @return Live capability flags, or empty flags for a closed window.
		PlatformCapabilities features() const;
		/// @brief Register a weak redraw callback if the current slot is free.
		/// @details Explicit redraw requests invoke this callback. Native
		/// invalidation of a Context window can publish WindowRedrawRequested.
		/// @param callback Weak reference to a caller-owned callback.
		/// @return True when an open window accepted the registration.
		bool onRedraw(std::weak_ptr<std::function<void()>> callback);
		/// @brief Request native text keyboard visibility.
		/// @param visible Whether to show or hide the keyboard.
		/// @return True if the backend accepted the request.
		bool keyboardVisible(bool visible);
		/// @brief Apply the owner's decision on a cancellable close request.
		/// @param accept True to close the window, false to keep it open.
		void resolveCloseRequest(bool accept);

		/// @return The open window's identity, or an invalid identity after
		/// close.
		[[nodiscard]] WindowId id() const noexcept;

		/// @brief Return the surface identity from the last consumed Context
		/// event. External queue consumers can read the ID from each lifecycle
		/// event or query Context::findSurfaceWindow for immediate
		/// availability.
		/// @return Id of the surface.
		[[nodiscard]] SurfaceId surfaceId() const noexcept {
			return state_.surfaceIdentity;
		}

		/// @brief Report whether the dispatched state has a presentation
		/// surface.
		/// @return True when the dispatched snapshot has a surface.
		[[nodiscard]] bool hasSurface() const noexcept {
			return state_.surface;
		}

		/// @return State consumed through Context. Query on the event thread.
		[[nodiscard]] const WindowState& state() const noexcept {
			return state_;
		}

	private:
		friend class Context;
		friend class EventWaiter;
		bool openSurface(const WindowConfig& config);
		WindowId registration_{};
		WindowState state_;
		Context& context_;
		detail::ContextBorrower borrower_{context_};
		bool create(const WindowConfig& config);
		std::unique_ptr<detail::Surface> surface_;
	};

}  // namespace ladybyte::platform
