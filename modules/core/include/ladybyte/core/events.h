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
	using DeviceId = std::uint64_t;
	/// @brief Duration type used for timestamps, delays and timeouts.
	using Nanoseconds = std::chrono::nanoseconds;
	/// @brief Routing group derived from the active payload type.
	enum class Category {
		/// @brief Window geometry, focus and lifetime.
		Window,
		/// @brief Key transitions and layout changes.
		Keyboard,
		/// @brief Pointer movement, buttons and scroll.
		Mouse,
		/// @brief Contact tracking and cancellation.
		Touch,
		/// @brief Controller connections and input.
		Gamepad,
		/// @brief Committed text and input method composition.
		Text,
		/// @brief Application lifecycle and memory pressure.
		Application,
		/// @brief Drawable creation, resize and loss.
		Surface,
		/// @brief Display, file drop, theme and power notifications.
		System
	};
	/// @brief Unit of both components of a scroll delta.
	enum class ScrollUnit {
		/// @brief Logical lines of text.
		lines,
		/// @brief Pixel displacement.
		pixels
	};
	/// @brief Mouse button identity independent of native button numbering.
	enum class Button {
		/// @brief Left mouse button.
		left,
		/// @brief Middle or wheel button.
		middle,
		/// @brief Right mouse button.
		right,
		/// @brief Backward navigation button.
		back,
		/// @brief Forward navigation button.
		forward
	};
	/// @brief Bit flags carried by keyboard events.
	enum class Modifier : unsigned {
		/// @brief Shift key held.
		shift = 1,
		/// @brief Control key held.
		control = 2,
		/// @brief Alt or Option key held.
		alt = 4,
		/// @brief Platform system modifier held.
		super = 8
	};
	/// @brief Analog gamepad control reported by GamepadAxisChanged.
	enum class Axis {
		/// @brief Left stick horizontal component.
		leftX,
		/// @brief Left stick vertical component.
		leftY,
		/// @brief Right stick horizontal component.
		rightX,
		/// @brief Right stick vertical component.
		rightY,
		/// @brief Left analog trigger.
		leftTrigger,
		/// @brief Right analog trigger.
		rightTrigger
	};
	/// @brief Two-dimensional position or displacement in the units of its
	/// event.
	struct Point {
		/// @brief Horizontal component.
		double x{};
		/// @brief Vertical component.
		double y{};
	};
	/// @brief A new window has been attached to the application.
	struct WindowCreated {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Window;
		/// @brief Client width in logical units.
		int width{};
		/// @brief Client height in logical units.
		int height{};
	};
	/// @brief A window has closed and its state has been removed.
	struct WindowDestroyed {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Window;
	};
	/// @brief A native close request awaiting an application decision.
	struct WindowCloseRequested {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Window;
	};
	/// @brief Logical client dimensions have changed.
	struct WindowResized {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Window;
		/// @brief Client width in logical units.
		int width{};
		/// @brief Client height in logical units.
		int height{};
	};
	/// @brief The window has moved on the desktop.
	struct WindowMoved {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Window;
		/// @brief Horizontal desktop coordinate.
		int x{};
		/// @brief Vertical desktop coordinate.
		int y{};
	};
	/// @brief The window gained input focus.
	struct WindowFocused {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Window;
	};
	/// @brief The window lost focus. Held controls may receive synthetic
	/// releases.
	struct WindowUnfocused {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Window;
	};
	/// @brief The window was minimized and presentation should pause.
	struct WindowMinimized {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Window;
	};
	/// @brief The window entered its maximized state.
	struct WindowMaximized {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Window;
	};
	/// @brief The window returned to its normal state.
	struct WindowRestored {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Window;
	};
	/// @brief The ratio between physical pixels and logical units changed.
	struct WindowScaleChanged {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Window;
		/// @brief New number of pixels per logical unit.
		double scale{1};
	};
	/// @brief The drawable pixel dimensions changed independently of logical
	/// size.
	struct FramebufferResized {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Window;
		/// @brief Drawable width in pixels.
		int width{};
		/// @brief Drawable height in pixels.
		int height{};
	};
	/// @brief A keyboard key transitioned to down.
	struct KeyPressed {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Keyboard;
		/// @brief Physical key position.
		unsigned physical{};
		/// @brief Layout-dependent key value.
		unsigned logical{};
		/// @brief Active Modifier bits.
		unsigned modifiers{};
	};
	/// @brief A keyboard key transitioned to up.
	struct KeyReleased {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Keyboard;
		/// @brief Physical key position.
		unsigned physical{};
		/// @brief Layout-dependent key value.
		unsigned logical{};
		/// @brief Active Modifier bits.
		unsigned modifiers{};
	};
	/// @brief A held key generated an auto-repeat sample.
	struct KeyRepeated {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Keyboard;
		/// @brief Physical key position.
		unsigned physical{};
		/// @brief Layout-dependent key value.
		unsigned logical{};
		/// @brief Active Modifier bits.
		unsigned modifiers{};
	};
	/// @brief The mapping between physical and logical keys changed.
	struct KeyboardLayoutChanged {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Keyboard;
	};
	/// @brief A mouse button transitioned to down.
	struct MouseButtonPressed {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Mouse;
		/// @brief Mouse button that changed state.
		Button button{};
		/// @brief Contact or pointer position in logical client units.
		Point position{};
	};
	/// @brief A mouse button transitioned to up.
	struct MouseButtonReleased {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Mouse;
		/// @brief Mouse button that changed state.
		Button button{};
		/// @brief Contact or pointer position in logical client units.
		Point position{};
	};
	/// @brief Absolute pointer motion or a relative motion sample.
	struct MouseMoved {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Mouse;
		/// @brief Logical pointer position for absolute motion.
		Point position{};
		/// @brief Displacement or raw relative counts.
		Point delta{};
		/// @brief True for relative motion without a new absolute position.
		bool relative{};
	};
	/// @brief Scroll distance along the horizontal and vertical axes.
	struct MouseScrolled {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Mouse;
		/// @brief Signed horizontal and vertical scroll distances.
		Point delta{};
		/// @brief Unit used for both scroll distances.
		ScrollUnit unit{};
	};
	/// @brief The pointer entered the client area.
	struct MouseEntered {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Mouse;
	};
	/// @brief The pointer left the client area.
	struct MouseLeft {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Mouse;
	};
	/// @brief Native mouse capture ended. Cancel any pending mouse action.
	struct MouseCaptureLost {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Mouse;
	};
	/// @brief A new touch contact began.
	struct TouchStarted {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Touch;
		/// @brief Contact identifier within the source device.
		std::int64_t contact{};
		/// @brief Contact or pointer position in logical client units.
		Point position{};
	};
	/// @brief An active contact changed position.
	struct TouchMoved {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Touch;
		/// @brief Contact identifier within the source device.
		std::int64_t contact{};
		/// @brief Contact or pointer position in logical client units.
		Point position{};
	};
	/// @brief A contact ended normally.
	struct TouchEnded {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Touch;
		/// @brief Contact identifier within the source device.
		std::int64_t contact{};
		/// @brief Contact or pointer position in logical client units.
		Point position{};
	};
	/// @brief A contact ended without completing its gesture.
	struct TouchCancelled {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Touch;
		/// @brief Contact identifier within the source device.
		std::int64_t contact{};
		/// @brief Contact or pointer position in logical client units.
		Point position{};
	};
	/// @brief A gamepad became available on the event device.
	struct GamepadConnected {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Gamepad;
	};
	/// @brief A gamepad disconnected and its held inputs must be released.
	struct GamepadDisconnected {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Gamepad;
	};
	/// @brief A gamepad button was pressed.
	struct GamepadButtonPressed {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Gamepad;
		/// @brief Controller button identifier.
		unsigned button{};
	};
	/// @brief A gamepad button was released.
	struct GamepadButtonReleased {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Gamepad;
		/// @brief Controller button identifier.
		unsigned button{};
	};
	/// @brief A gamepad analog control changed.
	struct GamepadAxisChanged {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Gamepad;
		/// @brief Stick axis or trigger that changed.
		Axis axis{};
		/// @brief Latest analog reading from the device.
		float value{};
	};
	/// @brief Text committed by a keyboard or input method.
	struct TextInput {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Text;
		/// @brief Committed UTF-8 string.
		std::string text;
	};
	/// @brief An input method began composing text.
	struct TextCompositionStarted {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Text;
	};
	/// @brief The current composition changed before commit.
	struct TextCompositionUpdated {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Text;
		/// @brief Provisional UTF-8 text.
		std::string text;
	};
	/// @brief Text composition finished.
	struct TextCompositionEnded {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Text;
	};
	/// @brief The input method discarded its composition.
	struct TextCompositionCancelled {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Text;
	};
	/// @brief Application initialization completed and updates can begin.
	struct ApplicationStarted {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Application;
	};
	/// @brief Request an orderly application shutdown.
	struct ApplicationQuitRequested {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Application;
	};
	/// @brief The application became active.
	struct ApplicationActivated {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Application;
	};
	/// @brief The application lost activation.
	struct ApplicationDeactivated {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Application;
	};
	/// @brief The application paused regular updates.
	struct ApplicationSuspended {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Application;
	};
	/// @brief Regular updates resumed after suspension.
	struct ApplicationResumed {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Application;
	};
	/// @brief The application moved into the background.
	struct ApplicationEnteredBackground {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Application;
	};
	/// @brief The application returned to the foreground.
	struct ApplicationEnteredForeground {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Application;
	};
	/// @brief The host requested that applications reduce memory use.
	struct ApplicationLowMemory {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Application;
	};
	/// @brief A presentation surface became available for a window.
	struct SurfaceCreated {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Surface;
	};
	/// @brief A window lost its presentation surface and may later regain it.
	struct SurfaceDestroyed {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Surface;
	};
	/// @brief The native surface changed pixel dimensions.
	struct SurfaceResized {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Surface;
		/// @brief Drawable width in pixels.
		int width{};
		/// @brief Drawable height in pixels.
		int height{};
	};
	/// @brief The user dropped files on the application.
	struct FilesDropped {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::System;
		/// @brief Paths supplied by the drop operation.
		std::vector<std::string> paths;
	};
	/// @brief A display was added to the host configuration.
	struct DisplayConnected {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::System;
		/// @brief Host identifier of the new display.
		std::uint64_t display{};
	};
	/// @brief A display was removed from the host configuration.
	struct DisplayDisconnected {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::System;
		/// @brief Host identifier of the removed display.
		std::uint64_t display{};
	};
	/// @brief A connected display changed configuration.
	struct DisplayConfigurationChanged {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::System;
		/// @brief Host identifier of the affected display.
		std::uint64_t display{};
	};
	/// @brief System appearance changed. Refresh theme-dependent resources.
	struct ThemeChanged {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::System;
	};
	/// @brief The host reported a change in power state.
	struct PowerStateChanged {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::System;
	};

	/// @brief Owning variant of all payload types accepted by the queue.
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
		/// @brief Data identifying the event type and its associated values.
		Payload payload;
		/// @brief Target window, or zero for an application-wide event.
		WindowId window{};
		/// @brief Device that generated this event.
		DeviceId device{};
		/// @brief True for generated input such as a release after focus loss.
		bool synthetic{};
		/// @brief Steady-clock timestamp. The queue fills in zero on
		/// publication.
		Nanoseconds timestamp{};
		/// @brief Increasing sequence assigned to each successful queue
		/// publication.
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
	enum class Publication {
		/// @brief Appended a new queue entry.
		published,
		/// @brief Combined the event with the last pending entry.
		merged,
		/// @brief Capacity reached without a compatible merge.
		full,
		/// @brief Queue shutdown prevents further publication.
		closed,
		/// @brief Storage allocation failed.
		noMemory
	};
	/// @brief Cumulative counts and peak queued event count since construction.
	struct QueueStats {
		/// @brief Total publication attempts.
		std::uint64_t received{};
		/// @brief Successful publications including merges.
		std::uint64_t published{};
		/// @brief Publications combined with the queue tail.
		std::uint64_t merged{};
		/// @brief Failed publication attempts.
		std::uint64_t rejected{};
		/// @brief Largest number of pending events.
		std::uint64_t peak{};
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
	enum class Stage {
		/// @brief Inspect events before UI routing.
		filter,
		/// @brief Route interactions to user interface controls.
		ui,
		/// @brief Run application listeners after UI routing.
		application,
		/// @brief Run game listeners after application handlers.
		game
	};
	/// @brief Select a routing stage and require all specified identities to
	/// match.
	struct Filter {
		/// @brief Dispatch phase in which the listener runs.
		Stage stage = Stage::application;
		/// @brief Match only this payload group when set.
		std::optional<Category> category;
		/// @brief Match only this window when set.
		std::optional<WindowId> window;
		/// @brief Match only this device when set.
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
