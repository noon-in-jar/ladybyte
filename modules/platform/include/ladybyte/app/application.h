/// @file
/// @brief Application lifecycle, window state and execution policies.
#pragma once
#include <ladybyte/app/input.h>
#include <ladybyte/app/window.h>
#include <thread>
namespace ladybyte::app {
	/// @brief Application phases independent of focus and surface availability.
	enum class Lifecycle {
		uninitialized,
		initializing,
		running,
		suspended,
		stopping,
		terminated
	};
	/// @brief Choose continuous updates, interruptible waits or host callbacks.
	enum class Execution { continuous, eventDriven, host };
	/// @brief Last dispatched logical geometry, framebuffer pixels and window
	/// flags.
	struct WindowState {
		int	   width{}, height{}, pixelWidth{}, pixelHeight{}, x{}, y{};
		double scale{1};
		bool   focused{}, surface{}, minimized{}, maximized{};
	};
	/// @brief Total routed events and timing of the latest dispatch in
	/// nanoseconds.
	struct DispatchStats {
		std::uint64_t	  dispatched{};
		core::Nanoseconds latency{}, duration{};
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
		std::shared_ptr<core::EventQueue>	 queue;
		std::shared_ptr<detail::Waiter>		 waiter;
		std::unique_ptr<detail::FrameDriver> driver;
		std::map<core::WindowId, Window>	 windows;
		std::map<core::WindowId, WindowState>					states;
		std::multimap<core::Nanoseconds, std::function<void()>> work;
		core::WindowId											next{};
		Lifecycle		  phase = Lifecycle::uninitialized;
		bool			  active_{}, visible_ = true, busy{};
		core::Nanoseconds last{};
		core::Dispatcher  dispatcher;
		Input			  devices;
		DispatchStats	  stats_;
		/// @brief Apply window and lifecycle changes. Reject invalid
		/// transitions.
		bool synchronize(const core::Event &);
		/// @brief Synchronize state, dispatch listeners and apply the close
		/// decision.
		void route(const core::Event &);
		/// @brief Check the current thread against the construction thread.
		bool onOwner() const;

	  public:
		/// @brief Frame callback receiving elapsed seconds while the
		/// application runs.
		using Update = std::function<void(float)>;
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
		bool schedule(core::Nanoseconds delay, std::function<void()> callback);
		/// @brief Create a window and enqueue its initial state after start().
		/// @param config Backend choice and creation settings.
		/// @return A nonzero window ID on success, otherwise zero.
		core::WindowId open(const WindowConfig &config = {});
		/// @brief Release a window immediately and queue its destruction
		/// events.
		/// @return True if the caller owned an open window with this ID.
		bool close(core::WindowId id);
		/// @brief Request a virtual keyboard or text focus for a window.
		/// @param id Target window.
		/// @param visible True to show, false to dismiss.
		/// @return False if unsupported or the request could not be issued.
		bool keyboardVisible(core::WindowId id, bool visible);
		/// @brief Query live capabilities. Unknown windows return empty
		/// capabilities.
		PlatformCapabilities features(core::WindowId id) const;
		/// @brief Return the selected backend or Automatic for an unknown
		/// window.
		WindowBackend backend(core::WindowId id) const;
		/// @brief Borrow the latest dispatched window state.
		/// @return Null before creation is dispatched or after destruction.
		/// Re-query after each frame.
		const WindowState *window(core::WindowId id) const;
		/// @brief Pump native events, dispatch one batch and run due work.
		/// @param update Optional callback invoked while running.
		/// @param timeout Maximum idle wait. Use zero in host callbacks.
		/// @return True to continue. False indicates shutdown or a failed or
		/// recursive frame.
		bool frame(const Update &update = {}, core::Nanoseconds timeout = {});
		/// @brief Start if needed and enter the requested execution mode.
		/// @param mode Hosted execution registers callbacks and returns
		/// immediately. Keep this object alive until shutdown.
		/// @param update Optional application update with elapsed seconds.
		/// @param idle Maximum wait in event-driven mode or during suspension.
		/// @return True for successful host registration or normal loop
		/// termination.
		bool run(Execution mode, const Update &update = {},
				 core::Nanoseconds idle = core::Nanoseconds::max());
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
		bool active() const {
			return active_;
		}
		/// @brief Return whether the application is in the foreground.
		bool visible() const {
			return visible_;
		}
		/// @brief Borrow input state synchronized before application callbacks.
		const Input &input() const {
			return devices;
		}
		/// @brief Borrow the application dispatcher for owner-thread
		/// subscriptions.
		core::Dispatcher &events() {
			return dispatcher;
		}
		/// @brief Share the queue with producers. It rejects new events after
		/// shutdown.
		std::shared_ptr<core::EventQueue> publisher() const {
			return queue;
		}
		/// @brief Copy dispatch counters and the latest processing times.
		DispatchStats stats() const {
			return stats_;
		}
	};
} // namespace ladybyte::app
