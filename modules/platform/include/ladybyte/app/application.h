/// @file
/// @brief Application lifecycle, window state and execution policies.
#pragma once
#include <ladybyte/app/events.h>
#include <ladybyte/app/input.h>
#include <ladybyte/app/window.h>
#include <ladybyte/core/types.h>
#include <thread>
namespace ladybyte::app {
	/// @brief Application phases independent of focus and surface availability.
	enum class Lifecycle {
		/// @brief Constructed before start().
		uninitialized,
		/// @brief Waiting for ApplicationStarted dispatch.
		initializing,
		/// @brief Processing frames and updates.
		running,
		/// @brief Processing events with updates paused.
		suspended,
		/// @brief Draining final events and releasing windows.
		stopping,
		/// @brief Shutdown complete, no more frames accepted.
		terminated
	};

	/// @brief Choose continuous updates, interruptible waits or host callbacks.
	enum class Execution {
		/// @brief Run frames without an idle wait while active.
		continuous,
		/// @brief Wait for native input, publication or scheduled work.
		eventDriven,
		/// @brief Register callbacks with the platform frame driver.
		host
	};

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

		bool foreground = true;
		bool fullscreen{};
		bool resizable{};
		bool decorated{};
		bool occluded{};
		bool alwaysOnTop{};
		bool transparent{};
		bool visible{};
		bool hovered{};
		bool active{};
		bool modal{};
		bool closeRequested{};
		core::f64 scaleX{1}, scaleY{1};
		DisplayId displayId{};
		Insets safeArea{};
		/// @brief Increments each time a surface becomes available for this window.
		core::u64 surfaceGeneration{};

		bool is_focused() const noexcept {
			return focused;
		}
		bool is_surface_available() const noexcept {
			return surface;
		}
		bool is_minimized() const noexcept {
			return minimized;
		}
		bool is_maximized() const noexcept {
			return maximized;
		}
		bool is_visible() const noexcept {
			return visible && foreground && !minimized;
		}
		bool is_fullscreen() const noexcept {
			return fullscreen;
		}
		bool is_resizable() const noexcept { return resizable; }
		bool is_resizeable() const noexcept { return is_resizable(); }
		bool is_decorated() const noexcept {
			return decorated;
		}
		bool is_occluded() const noexcept {
			return occluded;
		}
		bool is_always_on_top() const noexcept { return alwaysOnTop; }
		bool is_alwaysOnTop() const noexcept { return is_always_on_top(); }
		bool is_hovered() const noexcept { return hovered; }
		bool is_active() const noexcept { return active; }
		bool is_modal() const noexcept { return modal; }
		bool is_close_requested() const noexcept { return closeRequested; }
		bool is_transparent() const noexcept {
			return transparent;
		}
	};

	/// @brief Total routed events and timing of the latest dispatch in
	/// nanoseconds.
	struct DispatchStats {
		/// @brief Total number of events routed, including synthetic releases.
		core::u64 dispatched{};
		/// @brief Time between event timestamp and start of routing.
		Nanoseconds latency{};
		/// @brief Time spent processing the last routed event.
		Nanoseconds duration{};
	};

	namespace detail {
		struct Waiter;
		struct FrameDriver;
	} // namespace detail
	/// @brief Coordinate event routing, window lifetimes and frame updates.
	/// @warning Construct, use and destroy on the main UI thread. Give workers
	/// a copy of publisher().
	class Application final {
		const std::thread::id				 owner = std::this_thread::get_id();
		std::shared_ptr<EventQueue>			 queue;
		std::shared_ptr<detail::Waiter>		 waiter;
		std::unique_ptr<detail::FrameDriver> driver;
		std::map<WindowId, Window>			 windows;
		std::map<WindowId, WindowState>		 states;
		std::multimap<Nanoseconds, std::function<void()>> work;
		WindowId										  next{};
		Lifecycle	  phase = Lifecycle::uninitialized;
		bool		  active_{}, visible_ = true, busy{};
		Nanoseconds	  last{};
		Dispatcher	  dispatcher;
		Input		  devices;
		DispatchStats stats_;
		/// @brief Apply window and lifecycle changes. Reject invalid
		/// transitions.
		bool synchronize(const Event &);
		/// @brief Synchronize state, dispatch listeners and apply the close
		/// decision.
		void route(const Event &);
		/// @brief Check the current thread against the construction thread.
		bool onOwner() const;

	  public:
		/// @brief Frame callback receiving elapsed seconds while the
		/// application runs.
		using Update = std::function<void(core::f32)>;
		/// @brief Create an uninitialized application on the calling thread.
		/// @param coalesce Merge compatible adjacent high-frequency events.
		explicit Application(bool coalesce = false);
		/// @brief Shut down without dispatching pending callbacks.
		~Application();
		/// @brief Enter initialization and enqueue ApplicationStarted.
		/// @return True when the startup event was published.
		bool start();

		/// @brief Queue work on the application thread, including during
		/// suspension.
		/// @param delay Time from now. Negative values become zero.
		/// @param callback Work to run after event routing, before the update.
		/// @return False for empty work, a wrong thread or a stopping or
		/// terminated application.
		bool schedule(Nanoseconds delay, std::function<void()> callback);

		/// @brief Create a window and enqueue its initial state after start().
		/// @param config Backend choice and creation settings.
		/// @return A nonzero window ID on success, otherwise zero.
		WindowId open(const WindowConfig &config = {});

		/// @brief Release a window immediately and queue its destruction
		/// events.
		/// @return True if the caller owned an open window with this ID.
		bool close(WindowId id);
		/// @brief Request a native change on the owner thread.
		bool perform(WindowId, WindowAction);
		bool show(WindowId id) { return perform(id, WindowAction::show); }
		bool hide(WindowId id) { return perform(id, WindowAction::hide); }
		bool fullscreen(WindowId id) { return perform(id, WindowAction::fullscreen); }
		bool resizable(WindowId id) { return perform(id, WindowAction::resizable); }
		bool decorated(WindowId id) { return perform(id, WindowAction::decorated); }
		bool alwaysOnTop(WindowId id) { return perform(id, WindowAction::alwaysOnTop); }
		bool transparent(WindowId id) { return perform(id, WindowAction::transparent); }
		bool minimize(WindowId id) { return perform(id, WindowAction::minimize); }
		bool maximize(WindowId id) { return perform(id, WindowAction::maximize); }
		bool restore(WindowId id) { return perform(id, WindowAction::restore); }
		bool activate(WindowId id) { return perform(id, WindowAction::activate); }

		/// @brief Submit a frame on the owner thread while the application and
		/// surface are active.
		Presentation present(WindowId, PixelBuffer);

		/// @brief Borrow the current headless pixels until the next
		/// presentation or window close.
		PixelBuffer framebuffer(WindowId) const;

		/// @brief Notify a window's redraw listener if present. Return false
		/// for a wrong thread or unknown ID.
		bool requestRedraw(WindowId);

		/// @brief Owner-thread callback used to schedule repaint work.
		using Redraw = std::function<void()>;

		/// @brief Register a weak listener for an open window. Keep the
		/// callable alive to continue receiving requests.
		/// @return False for the wrong thread, an unknown window or an existing
		/// live listener.
		bool onRedraw(WindowId, std::weak_ptr<Redraw>);

		/// @brief Request a virtual keyboard or text focus for a window.
		/// @param id Target window.
		/// @param visible True to show, false to dismiss.
		/// @return False if unsupported or the request could not be issued.
		bool keyboardVisible(WindowId id, bool visible);

		/// @brief Query live capabilities. Unknown windows return empty
		/// capabilities.
		PlatformCapabilities features(WindowId id) const;

		/// @brief Return the selected backend or Automatic for an unknown
		/// window.
		WindowBackend backend(WindowId id) const;

		/// @brief Borrow the latest dispatched window state.
		/// @return Null before creation is dispatched or after destruction.
		/// Re-query after each frame.
		const WindowState *window(WindowId id) const;

		/// @brief Pump native events, dispatch one batch and run due work.
		/// @param update Optional callback invoked while running.
		/// @param timeout Maximum idle wait. Use zero in host callbacks.
		/// @return True to continue. False indicates shutdown or a failed or
		/// recursive frame.
		bool frame(const Update &update = {}, Nanoseconds timeout = {});

		/// @brief Start if needed and enter the requested execution mode.
		/// @param mode Hosted execution registers callbacks and returns
		/// immediately. Keep this object alive until shutdown.
		/// @param update Optional application update with elapsed seconds.
		/// @param idle Maximum wait in event-driven mode or during suspension.
		/// @return True for successful host registration or normal loop
		/// termination.
		bool run(Execution mode, const Update &update = {},
				 Nanoseconds idle = Nanoseconds::max());

		/// @brief Stop scheduling, release windows and disable dispatch
		/// immediately. Use ApplicationQuitRequested for an orderly final
		/// dispatch.
		void shutdown();

		/// @brief Return the current phase, including transitions already
		/// dispatched.
		Lifecycle lifecycle() const {
			return phase;
		}

		/// @brief Return the most recent application activation state.
		bool is_active() const {
			return active_;
		}

		/// @brief Return whether the application is in the foreground.
		bool is_visible() const {
			return visible_;
		}

		bool active() const { return is_active(); }
		bool visible() const { return is_visible(); }
		/// @brief Borrow input state synchronized before application callbacks.
		const Input &input() const {
			return devices;
		}

		/// @brief Borrow the application dispatcher for owner-thread
		/// subscriptions.
		Dispatcher &events() {
			return dispatcher;
		}

		/// @brief Share the queue with producers. It rejects new events after
		/// shutdown.
		std::shared_ptr<EventQueue> publisher() const {
			return queue;
		}

		/// @brief Copy dispatch counters and the latest processing times.
		DispatchStats stats() const {
			return stats_;
		}
	};
} // namespace ladybyte::app
