/// @file
/// @brief Application lifecycle, window state and execution policies.
#pragma once
#include <ladybyte/app/events.h>
#include <ladybyte/app/input.h>
#include <ladybyte/app/window.h>
#include <ladybyte/core/types.h>
#include <ladybyte/platform/execution.h>
#include <thread>
/// @brief Application lifecycle, event routing and input state.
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

		/// @brief Application foreground state, initially true.
		bool foreground = true;
		/// @brief Last reported fullscreen state.
		bool fullscreen{};
		/// @brief Whether native resizing is enabled. Initially inferred for desktop backends.
		bool resizable{};
		/// @brief Whether native decorations are enabled. Initially inferred for desktop backends.
		bool decorated{};
		/// @brief Last reported occlusion state.
		bool occluded{};
		/// @brief Last reported topmost state.
		bool alwaysOnTop{};
		/// @brief Last reported transparency state.
		bool transparent{};
		/// @brief Last reported native visibility before foreground and minimization checks.
		bool visible{};
		/// @brief Pointer is inside the client area according to enter and leave events.
		bool hovered{};
		/// @brief Last reported window activation, also updated by focus transitions.
		bool active{};
		/// @brief Last reported modality.
		bool modal{};
		/// @brief True during dispatch of this window’s close request.
		bool closeRequested{};
		/// @brief Framebuffer pixels per horizontal logical unit.
		core::f64 scaleX{1};
		/// @brief Framebuffer pixels per vertical logical unit.
		core::f64 scaleY{1};
		/// @brief Last reported display identity, zero when unknown.
		DisplayId displayId{};
		/// @brief Last reported safe-area insets in logical units.
		Insets safeArea{};
		/// @brief Increments each time a surface becomes available for this window.
		core::u64 surfaceGeneration{};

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
		/// @return True when visible, in the foreground and outside the minimized state.
		bool is_visible() const noexcept {
			return visible && foreground && !minimized;
		}
		/// @return The current value of the fullscreen flag.
		bool is_fullscreen() const noexcept {
			return fullscreen;
		}
		/// @return The current value of the resizable flag.
		bool is_resizable() const noexcept { return resizable; }
		/// @brief Compatibility spelling of is_resizable().
		/// @return The current value of the resizable flag.
		bool is_resizeable() const noexcept { return is_resizable(); }
		/// @return The current value of the decorated flag.
		bool is_decorated() const noexcept {
			return decorated;
		}
		/// @return The current value of the occluded flag.
		bool is_occluded() const noexcept {
			return occluded;
		}
		/// @return The current value of the alwaysOnTop flag.
		bool is_always_on_top() const noexcept { return alwaysOnTop; }
		/// @brief Compatibility spelling of is_always_on_top().
		/// @return The current value of the alwaysOnTop flag.
		bool is_alwaysOnTop() const noexcept { return is_always_on_top(); }
		/// @return The current value of the hovered flag.
		bool is_hovered() const noexcept { return hovered; }
		/// @return The current value of the active flag.
		bool is_active() const noexcept { return active; }
		/// @return The current value of the modal flag.
		bool is_modal() const noexcept { return modal; }
		/// @return The current value of the closeRequested flag.
		bool is_close_requested() const noexcept { return closeRequested; }
		/// @return The current value of the transparent flag.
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

	/// @brief Coordinate event routing, window lifetimes and frame updates.
	/// @warning Construct, use and destroy on the main UI thread. Give workers
	/// a copy of publisher().
	class Application final {
		const std::thread::id				 owner = std::this_thread::get_id();
		platform::Context &context;
		platform::detail::ContextBorrower borrower{context};
		std::shared_ptr<EventQueue>			 queue;
		std::optional<platform::EventWaiter>		 waiter;
		std::unique_ptr<platform::FrameDriver> driver;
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
		/// application runs. Invoked synchronously on the owner thread after
		/// event dispatch and scheduled work.
		using Update = std::function<void(core::f32)>;
		/// @brief Create an uninitialized application on the calling thread.
		/// @param context Borrowed platform session that outlives the application.
		/// @param coalesce Merge compatible adjacent high-frequency events.
		explicit Application(platform::Context &context, bool coalesce = false);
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
		/// @param id Target window.
		bool close(WindowId id);
		/// @brief Request a native change on the owner thread.
		/// @param id Target window.
		/// @param action Native request.
		/// @return Whether the backend accepted the command.
		bool perform(WindowId id, WindowAction action);
		/// @brief Show the window.
		/// @param id Target window.
		/// @return Whether the backend accepted the command.
		bool show(WindowId id) { return perform(id, WindowAction::show); }
		/// @brief Hide the window.
		/// @param id Target window.
		/// @return Whether the backend accepted the command.
		bool hide(WindowId id) { return perform(id, WindowAction::hide); }
		/// @brief Request a fullscreen transition.
		/// @param id Target window.
		/// @return Whether the backend accepted the command.
		bool fullscreen(WindowId id) { return perform(id, WindowAction::fullscreen); }
		/// @brief Toggle native resizing where supported.
		/// @param id Target window.
		/// @return Whether the backend accepted the command.
		bool resizable(WindowId id) { return perform(id, WindowAction::resizable); }
		/// @brief Toggle native window decorations where supported.
		/// @param id Target window.
		/// @return Whether the backend accepted the command.
		bool decorated(WindowId id) { return perform(id, WindowAction::decorated); }
		/// @brief Request a change to the topmost window level.
		/// @param id Target window.
		/// @return Whether the backend accepted the command.
		bool alwaysOnTop(WindowId id) { return perform(id, WindowAction::alwaysOnTop); }
		/// @brief Request a change to native window transparency.
		/// @param id Target window.
		/// @return Whether the backend accepted the command.
		bool transparent(WindowId id) { return perform(id, WindowAction::transparent); }
		/// @brief Request minimization.
		/// @param id Target window.
		/// @return Whether the backend accepted the command.
		bool minimize(WindowId id) { return perform(id, WindowAction::minimize); }
		/// @brief Request maximization.
		/// @param id Target window.
		/// @return Whether the backend accepted the command.
		bool maximize(WindowId id) { return perform(id, WindowAction::maximize); }
		/// @brief Request restoration from a minimized or maximized state.
		/// @param id Target window.
		/// @return Whether the backend accepted the command.
		bool restore(WindowId id) { return perform(id, WindowAction::restore); }
		/// @brief Request foreground activation.
		/// @param id Target window.
		/// @return Whether the backend accepted the command.
		bool activate(WindowId id) { return perform(id, WindowAction::activate); }

		/// @brief Submit a frame on the owner thread while the application and
		/// surface are active.
		/// @param id Target window.
		/// @param frame Borrowed pixel data.
		/// @return Submission result, or unavailable if the application cannot present.
		Presentation present(WindowId id, PixelBuffer frame);

		/// @brief Borrow the current headless pixels until the next
		/// presentation or window close.
		/// @param id Target window.
		/// @return Current borrowed headless pixels, or an empty view.
		PixelBuffer framebuffer(WindowId id) const;

		/// @brief Notify a window's redraw listener if present. Return false
		/// for a wrong thread or unknown ID.
		/// @param id Target window.
		/// @return True when the window was found on the owner thread, including when there was no listener.
		bool requestRedraw(WindowId id);

		/// @brief Owner-thread callback used to schedule repaint work.
		/// Redraw requests can invoke it synchronously. Keep the callable and
		/// its captured objects alive while it is registered.
		using Redraw = std::function<void()>;

		/// @brief Register a weak listener for an open window. Keep the
		/// callable alive to continue receiving requests.
		/// @return False for the wrong thread, an unknown window or an existing
		/// live listener.
		/// @param id Target window.
		/// @param callback Weak handle to the callable. Keep a strong reference in client code.
		bool onRedraw(WindowId id, std::weak_ptr<Redraw> callback);

		/// @brief Request a virtual keyboard or text focus for a window.
		/// @param id Target window.
		/// @param visible True to show, false to dismiss.
		/// @return False if unsupported or the request could not be issued.
		bool keyboardVisible(WindowId id, bool visible);

		/// @brief Query live capabilities. Unknown windows return empty
		/// capabilities.
		/// @param id Target window.
		/// @return Live feature flags, or empty flags for an unknown window.
		PlatformCapabilities features(WindowId id) const;

		/// @brief Return the selected backend or Automatic for an unknown
		/// window.
		/// @param id Target window.
		/// @return The selected backend, or Automatic for an unknown window.
		WindowBackend backend(WindowId id) const;

		/// @brief Borrow the latest dispatched window state.
		/// @return Null before creation is dispatched or after destruction.
		/// Re-query after each frame.
		/// @param id Target window.
		const WindowState *window(WindowId id) const;

		/// @brief Pump native events, dispatch one batch and run due work.
		/// @param update Optional callback invoked while running.
		/// @param timeout Maximum idle wait. Use zero in host callbacks.
		/// @return True to continue. False indicates shutdown or a failed or
		/// recursive frame.
		bool frame(const Update &update = {}, Nanoseconds timeout = {});

		/// @brief Run the continuous loop.
		/// @return EXIT_SUCCESS after normal termination, EXIT_FAILURE otherwise.
		int run();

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
		/// @return The current phase.
		Lifecycle lifecycle() const {
			return phase;
		}

		/// @brief Return the most recent application activation state.
		/// @return True after activation until deactivation.
		bool is_active() const {
			return active_;
		}

		/// @brief Return whether the application is in the foreground.
		/// @return True while the application is in the foreground.
		bool is_visible() const {
			return visible_;
		}

		/// @return The same activation state as is_active().
		bool active() const { return is_active(); }
		/// @return The same foreground state as is_visible().
		bool visible() const { return is_visible(); }
		/// @brief Borrow input state synchronized before application callbacks.
		/// @return The application-owned input tracker.
		const Input &input() const {
			return devices;
		}

		/// @brief Borrow the application dispatcher for owner-thread
		/// subscriptions.
		/// @return The application-owned dispatcher.
		Dispatcher &events() {
			return dispatcher;
		}

		/// @brief Share the queue with producers. It rejects new events after
		/// shutdown.
		/// @return Shared ownership of the event queue.
		std::shared_ptr<EventQueue> publisher() const {
			return queue;
		}

		/// @brief Copy dispatch counters and the latest processing times.
		/// @return A snapshot of the routing counters and timings.
		DispatchStats stats() const {
			return stats_;
		}
	};
} // namespace ladybyte::app
