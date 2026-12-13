/// @file
/// @brief Owned events, concurrent publication and typed dispatch.
#pragma once
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <functional>
#include <ladybyte/core/memory/allocator.h>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace ladybyte::core {
	/// @brief Application-local window identity. Zero denotes no specific
	/// window.
	using WindowId = std::uint64_t;
	/// @brief Input source within a window. Zero is also the default keyboard.
	using DeviceId	  = std::uint64_t;
	using Nanoseconds = std::chrono::nanoseconds;
	/// @brief Routing group derived from the active payload type.
	enum class Category {
		Window,
		Keyboard,
		Mouse,
		Touch,
		Gamepad,
		Text,
		Application,
		Surface,
		System
	};
	enum class ScrollUnit { lines, pixels };
	enum class Button { left, middle, right, back, forward };
	enum class Modifier : unsigned {
		shift	= 1,
		control = 2,
		alt		= 4,
		super	= 8
	};
	enum class Axis { leftX, leftY, rightX, rightY, leftTrigger, rightTrigger };
	struct Point {
		double x{}, y{};
	};
	struct WindowCreated {
		static constexpr Category category = Category::Window;
		int						  width{}, height{};
	};
	struct WindowDestroyed {
		static constexpr Category category = Category::Window;
	};
	struct WindowCloseRequested {
		static constexpr Category category = Category::Window;
	};
	struct WindowResized {
		static constexpr Category category = Category::Window;
		int						  width{}, height{};
	};
	struct WindowMoved {
		static constexpr Category category = Category::Window;
		int						  x{}, y{};
	};
	struct WindowFocused {
		static constexpr Category category = Category::Window;
	};
	struct WindowUnfocused {
		static constexpr Category category = Category::Window;
	};
	struct WindowMinimized {
		static constexpr Category category = Category::Window;
	};
	struct WindowMaximized {
		static constexpr Category category = Category::Window;
	};
	struct WindowRestored {
		static constexpr Category category = Category::Window;
	};
	struct WindowScaleChanged {
		static constexpr Category category = Category::Window;
		double					  scale{1};
	};
	struct FramebufferResized {
		static constexpr Category category = Category::Window;
		int						  width{}, height{};
	};
	struct KeyPressed {
		static constexpr Category category = Category::Keyboard;
		unsigned				  physical{}, logical{}, modifiers{};
	};
	struct KeyReleased {
		static constexpr Category category = Category::Keyboard;
		unsigned				  physical{}, logical{}, modifiers{};
	};
	struct KeyRepeated {
		static constexpr Category category = Category::Keyboard;
		unsigned				  physical{}, logical{}, modifiers{};
	};
	struct KeyboardLayoutChanged {
		static constexpr Category category = Category::Keyboard;
	};
	struct MouseButtonPressed {
		static constexpr Category category = Category::Mouse;
		Button					  button{};
		Point					  position{};
	};
	struct MouseButtonReleased {
		static constexpr Category category = Category::Mouse;
		Button					  button{};
		Point					  position{};
	};
	struct MouseMoved {
		static constexpr Category category = Category::Mouse;
		Point					  position{}, delta{};
		bool					  relative{};
	};
	struct MouseScrolled {
		static constexpr Category category = Category::Mouse;
		Point					  delta{};
		ScrollUnit				  unit{};
	};
	struct MouseEntered {
		static constexpr Category category = Category::Mouse;
	};
	struct MouseLeft {
		static constexpr Category category = Category::Mouse;
	};
	struct MouseCaptureLost {
		static constexpr Category category = Category::Mouse;
	};
	struct TouchStarted {
		static constexpr Category category = Category::Touch;
		std::int64_t			  contact{};
		Point					  position{};
	};
	struct TouchMoved {
		static constexpr Category category = Category::Touch;
		std::int64_t			  contact{};
		Point					  position{};
	};
	struct TouchEnded {
		static constexpr Category category = Category::Touch;
		std::int64_t			  contact{};
		Point					  position{};
	};
	struct TouchCancelled {
		static constexpr Category category = Category::Touch;
		std::int64_t			  contact{};
		Point					  position{};
	};
	struct GamepadConnected {
		static constexpr Category category = Category::Gamepad;
	};
	struct GamepadDisconnected {
		static constexpr Category category = Category::Gamepad;
	};
	struct GamepadButtonPressed {
		static constexpr Category category = Category::Gamepad;
		unsigned				  button{};
	};
	struct GamepadButtonReleased {
		static constexpr Category category = Category::Gamepad;
		unsigned				  button{};
	};
	struct GamepadAxisChanged {
		static constexpr Category category = Category::Gamepad;
		Axis					  axis{};
		float					  value{};
	};
	struct TextInput {
		static constexpr Category category = Category::Text;
		std::string				  text;
	};
	struct TextCompositionStarted {
		static constexpr Category category = Category::Text;
	};
	struct TextCompositionUpdated {
		static constexpr Category category = Category::Text;
		std::string				  text;
	};
	struct TextCompositionEnded {
		static constexpr Category category = Category::Text;
	};
	struct TextCompositionCancelled {
		static constexpr Category category = Category::Text;
	};
	struct ApplicationStarted {
		static constexpr Category category = Category::Application;
	};
	struct ApplicationQuitRequested {
		static constexpr Category category = Category::Application;
	};
	struct ApplicationActivated {
		static constexpr Category category = Category::Application;
	};
	struct ApplicationDeactivated {
		static constexpr Category category = Category::Application;
	};
	struct ApplicationSuspended {
		static constexpr Category category = Category::Application;
	};
	struct ApplicationResumed {
		static constexpr Category category = Category::Application;
	};
	struct ApplicationEnteredBackground {
		static constexpr Category category = Category::Application;
	};
	struct ApplicationEnteredForeground {
		static constexpr Category category = Category::Application;
	};
	struct ApplicationLowMemory {
		static constexpr Category category = Category::Application;
	};
	struct SurfaceCreated {
		static constexpr Category category = Category::Surface;
	};
	struct SurfaceDestroyed {
		static constexpr Category category = Category::Surface;
	};
	struct SurfaceResized {
		static constexpr Category category = Category::Surface;
		int						  width{}, height{};
	};
	struct FilesDropped {
		static constexpr Category category = Category::System;
		std::vector<std::string>  paths;
	};
	struct DisplayConnected {
		static constexpr Category category = Category::System;
		std::uint64_t			  display{};
	};
	struct DisplayDisconnected {
		static constexpr Category category = Category::System;
		std::uint64_t			  display{};
	};
	struct DisplayConfigurationChanged {
		static constexpr Category category = Category::System;
		std::uint64_t			  display{};
	};
	struct ThemeChanged {
		static constexpr Category category = Category::System;
	};
	struct PowerStateChanged {
		static constexpr Category category = Category::System;
	};

	using Payload = std::variant<
		WindowCreated, WindowDestroyed, WindowCloseRequested, WindowResized,
		WindowMoved, WindowFocused, WindowUnfocused, WindowMinimized,
		WindowMaximized, WindowRestored, WindowScaleChanged, FramebufferResized,
		KeyPressed, KeyReleased, KeyRepeated, KeyboardLayoutChanged,
		MouseButtonPressed, MouseButtonReleased, MouseMoved, MouseScrolled,
		MouseEntered, MouseLeft, MouseCaptureLost, TouchStarted, TouchMoved,
		TouchEnded, TouchCancelled, GamepadConnected, GamepadDisconnected,
		GamepadButtonPressed, GamepadButtonReleased, GamepadAxisChanged,
		TextInput, TextCompositionStarted, TextCompositionUpdated,
		TextCompositionEnded, TextCompositionCancelled, ApplicationStarted,
		ApplicationQuitRequested, ApplicationActivated, ApplicationDeactivated,
		ApplicationSuspended, ApplicationResumed, ApplicationEnteredBackground,
		ApplicationEnteredForeground, ApplicationLowMemory, SurfaceCreated,
		SurfaceDestroyed, SurfaceResized, FilesDropped, DisplayConnected,
		DisplayDisconnected, DisplayConfigurationChanged, ThemeChanged,
		PowerStateChanged>;
	/// @brief An owned payload and its publication metadata.
	struct Event {
		Payload		  payload;
		WindowId	  window{};
		DeviceId	  device{};
		bool		  synthetic{};
		Nanoseconds	  timestamp{};
		std::uint64_t sequence{};
		/// @brief Return the routing group of the active payload.
		Category category() const {
			return std::visit([](const auto &p) { return p.category; },
							  payload);
		}
		/// @brief Return true only for a keyboard repeat.
		bool repeated() const {
			return std::holds_alternative<KeyRepeated>(payload);
		}
		/// @brief Inspect the payload without copying it.
		/// @tparam T A payload alternative.
		/// @return A borrowed pointer or null if another alternative is active.
		template<class T>
		const T *get() const {
			return std::get_if<T>(&payload);
		}
	};
	/// @brief Read the steady clock in nanoseconds from an unspecified epoch.
	Nanoseconds eventTime() noexcept;

	/// @brief Result of one publication attempt. Only published and merged
	/// succeed.
	enum class Publication { published, merged, full, closed, noMemory };
	/// @brief Cumulative counts and peak queued event count since construction.
	struct QueueStats {
		std::uint64_t received{}, published{}, merged{}, rejected{}, peak{};
	};
	/// @brief Thread-safe bridge from a producer to a native wait primitive.
	struct WakeTarget {
		/// @brief Release resources after all outstanding notifications finish.
		virtual ~WakeTarget() = default;
		/// @brief Interrupt a pending wait or retain a signal for the next
		/// wait.
		virtual void wake() noexcept = 0;
	};
	/// @brief Thread-safe FIFO with optional coalescing of adjacent samples.
	/// @warning Keep the queue alive until all callers and waiters finish.
	class EventQueue final {
		memory::System				storage;
		mutable std::mutex			mutex;
		std::condition_variable		ready;
		std::pmr::deque<Event>		events;
		const std::size_t			limit;
		const bool					coalesce;
		bool						stopped{}, signaled{};
		std::uint64_t				next{};
		QueueStats					counters;
		std::shared_ptr<WakeTarget> target;

	  public:
		/// @brief Create an empty queue.
		/// @param capacity Maximum pending events. Zero allows unlimited
		/// growth.
		/// @param merge Combine compatible motion, resize and scroll samples.
		/// @param allocator Optional borrowed allocator supporting arbitrary
		/// frees. It must outlive the queue.
		explicit EventQueue(std::size_t capacity = 0, bool merge = false,
							memory::Allocator *allocator = nullptr);
		/// @brief Assign a sequence number and supply a timestamp when zero.
		/// @param event Owned event to append or merge into the tail.
		/// @return Publication outcome. A rejected event is not retried.
		Publication publish(Event event);
		/// @brief Remove the oldest event or return an empty optional.
		std::optional<Event> pop();
		/// @brief Remove up to count events in publication order.
		/// @return An owned batch. Later publications remain queued.
		std::vector<Event> take(std::size_t count = SIZE_MAX);
		/// @brief Discard pending events without resetting counters or sequence
		/// numbers.
		void clear();
		/// @brief Return a snapshot of the pending event count.
		std::size_t size() const;
		/// @brief Copy queue diagnostics under the queue lock.
		QueueStats stats() const;
		/// @brief Replace the native wake bridge. Pass null to detach it.
		/// An in-flight notification may still reach the previous target.
		void setWakeTarget(std::shared_ptr<WakeTarget> value);
		/// @brief Signal waiters and the native bridge without publishing an
		/// event.
		void wake();
		/// @brief Wait for data, a wake signal or shutdown without consuming
		/// events.
		/// @param timeout Maximum duration. Nanoseconds::max() waits
		/// indefinitely.
		/// @return False on timeout or a closed, empty queue. An explicit wake
		/// can return true without data.
		bool wait(Nanoseconds timeout);
		/// @brief Reject new publications and wake waiters. Pending events
		/// remain readable.
		void shutdown();
		/// @brief Return whether shutdown has stopped publication.
		bool closed() const;
	};

	/// @brief Dispatch order, with registration order breaking ties.
	enum class Stage { filter, ui, application, game };
	/// @brief Select a routing stage and require all specified identities to
	/// match.
	struct Filter {
		Stage					stage = Stage::application;
		std::optional<Category> category;
		std::optional<WindowId> window;
		std::optional<DeviceId> device;
	};
	/// @brief Mutable decisions shared by listeners during one dispatch.
	class DispatchContext {
		friend class Dispatcher;
		bool handled_{}, stopped_{}, cancelled_{}, canCancel_{};

	  public:
		/// @brief Record handling while allowing subsequent listeners to run.
		void markHandled() {
			handled_ = true;
		}
		/// @brief Skip remaining listeners without cancelling the default
		/// action.
		void stopPropagation() {
			stopped_ = true;
		}
		/// @brief Cancel a close request when the backend allows it.
		/// @return True if the default action was cancelled.
		bool preventDefault() {
			return cancelled_ = canCancel_;
		}
		/// @brief Return whether a listener marked this event handled.
		bool handled() const {
			return handled_;
		}
		/// @brief Return whether propagation has stopped.
		bool stopped() const {
			return stopped_;
		}
		/// @brief Return whether default processing was cancelled.
		bool prevented() const {
			return cancelled_;
		}
	};
	/// @brief Move-only registration. Keep the handle alive to receive
	/// callbacks.
	class Subscription {
		friend class Dispatcher;
		std::shared_ptr<std::atomic_bool> active;

	  public:
		/// @brief Create an inactive handle.
		Subscription() = default;
		/// @brief Transfer responsibility for the registration.
		Subscription(Subscription &&) noexcept = default;
		/// @brief Release the current registration before taking ownership of
		/// another.
		Subscription &operator=(Subscription &&other) noexcept {
			if (this != &other) {
				reset();
				active = std::move(other.active);
			}
			return *this;
		}
		/// @brief Disable the registration even if the dispatcher has already
		/// shut down.
		~Subscription() {
			reset();
		}
		/// @brief Disable future calls. A callback already executing may
		/// finish.
		void reset() {
			if (active)
				*active = false;
			active.reset();
		}
	};
	/// @brief Route immutable events on the application thread.
	class Dispatcher final {
		using Handler = std::function<void(const Event &, DispatchContext &)>;
		struct Slot {
			Filter							  filter;
			Handler							  handler;
			std::shared_ptr<std::atomic_bool> active;
		};
		using Slots					 = std::vector<std::shared_ptr<Slot>>;
		std::shared_ptr<Slots> slots = std::make_shared<Slots>();
		bool				   busy{}, closed{};
		/// @brief Insert a listener after existing registrations in its stage.
		Subscription add(Handler, Filter);

	  public:
		/// @brief Construct an empty dispatcher.
		Dispatcher() = default;
		/// @brief Dispatchers own their registration lists exclusively.
		Dispatcher(const Dispatcher &) = delete;
		/// @brief Register a listener for one payload or the complete event.
		/// @tparam T Payload type or Event to receive metadata and all
		/// payloads.
		/// @param callback Callable accepting const T& and optionally
		/// DispatchContext&.
		/// @param filter Stage and optional category, window and device
		/// constraints.
		/// @return A handle that unsubscribes on destruction. New listeners
		/// join the next dispatch.
		template<class T = Event, class F>
		[[nodiscard]] Subscription subscribe(F callback, Filter filter = {}) {
			return add(
				[fn = std::move(callback)](const Event	   &e,
										   DispatchContext &c) mutable {
					auto invoke = [&](const T &value) {
						if constexpr (std::is_invocable_v<F &, const T &,
														  DispatchContext &>)
							fn(value, c);
						else
							fn(value);
					};
					if constexpr (std::is_same_v<T, Event>)
						invoke(e);
					else if (auto p = e.get<T>())
						invoke(*p);
				},
				filter);
		}
		/// @brief Invoke matching listeners synchronously in stage order.
		/// @param event Borrowed event valid throughout the call.
		/// @param allowClose Allow cancellation of a window close request.
		/// @return Final decisions, or an empty optional for recursive dispatch
		/// or a closed dispatcher.
		std::optional<DispatchContext> dispatch(const Event &event,
												bool allowClose = false);
		/// @brief Stop propagation and permanently disable subscriptions and
		/// dispatch.
		void shutdown();
	};
} // namespace ladybyte::core
