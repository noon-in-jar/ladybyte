/// @file
/// @brief Native window, input and application events.
#pragma once

#include <ladybyte/graphics/geometry.h>

#include <ladybyte/core/events/dispatcher.h>
#include <ladybyte/core/events/event_queue.h>
#include <string>
#include <vector>

namespace ladybyte::app {
	using core::f32;
	using core::f64;
	using core::i64;
	using core::u64;
	using core::events::DispatchContext;
	using core::events::Publication;
	using core::events::Subscription;
	using core::events::WakeTarget;
	using core::time::Nanoseconds;

	/// @brief Application-local window identity. Zero denotes no specific
	/// window.
	using WindowId = u64;
	/// @brief Host display identity. Zero denotes an unknown display.
	using DisplayId = u64;

	/// @brief Insets from each client edge, in logical units.
	struct Insets {
		f64 left{}, top{}, right{}, bottom{};
	};

	/// @brief Input source within a window. Zero is also the default keyboard.
	using DeviceId = u64;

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
		Lines,
		/// @brief Pixel displacement.
		Pixels,
		// Transitional spellings.
		lines  = Lines,
		pixels = Pixels,
	};

	/// @brief Mouse button identity independent of native button numbering.
	enum class Button {
		/// @brief Left mouse button.
		Left,
		/// @brief Middle or wheel button.
		Middle,
		/// @brief Right mouse button.
		Right,
		/// @brief Backward navigation button.
		Back,
		/// @brief Forward navigation button.
		Forward,
		// Transitional spellings.
		left	= Left,
		middle	= Middle,
		right	= Right,
		back	= Back,
		forward = Forward,
	};

	/// @brief Bit flags carried by keyboard events.
	enum class Modifier : unsigned {
		/// @brief Shift key held.
		Shift = 1,
		/// @brief Control key held.
		Control = 2,
		/// @brief Alt or Option key held.
		Alt = 4,
		/// @brief Platform system modifier held.
		Super = 8,
		// Transitional spellings.
		shift	= Shift,
		control = Control,
		alt		= Alt,
		super	= Super,
	};

	/// @brief Analog gamepad control reported by GamepadAxisChanged.
	enum class Axis {
		/// @brief Left stick horizontal component.
		LeftX,
		/// @brief Left stick vertical component.
		LeftY,
		/// @brief Right stick horizontal component.
		RightX,
		/// @brief Right stick vertical component.
		RightY,
		/// @brief Left analog trigger.
		LeftTrigger,
		/// @brief Right analog trigger.
		RightTrigger,
		// Transitional spellings.
		leftX		 = LeftX,
		leftY		 = LeftY,
		rightX		 = RightX,
		rightY		 = RightY,
		leftTrigger	 = LeftTrigger,
		rightTrigger = RightTrigger,
	};

	using graphics::Point;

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
		f64 scale{1};
	};
	/// @brief A partial update from the window system. Empty fields leave the
	/// last observation intact.
	struct WindowPropertiesChanged {
		static constexpr Category category = Category::Window;
		std::optional<bool> visible, fullscreen, resizable, decorated, occluded,
			alwaysOnTop, active, modal, transparent;
		std::optional<DisplayId> displayId;
		std::optional<Insets> safeArea;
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
		i64 contact{};
		/// @brief Contact or pointer position in logical client units.
		Point position{};
	};
	/// @brief An active contact changed position.
	struct TouchMoved {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Touch;
		/// @brief Contact identifier within the source device.
		i64 contact{};
		/// @brief Contact or pointer position in logical client units.
		Point position{};
	};
	/// @brief A contact ended normally.
	struct TouchEnded {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Touch;
		/// @brief Contact identifier within the source device.
		i64 contact{};
		/// @brief Contact or pointer position in logical client units.
		Point position{};
	};
	/// @brief A contact ended without completing its gesture.
	struct TouchCancelled {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Touch;
		/// @brief Contact identifier within the source device.
		i64 contact{};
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
		f32 value{};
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
		u64 display{};
	};
	/// @brief A display was removed from the host configuration.
	struct DisplayDisconnected {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::System;
		/// @brief Host identifier of the removed display.
		u64 display{};
	};
	/// @brief A connected display changed configuration.
	struct DisplayConfigurationChanged {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::System;
		/// @brief Host identifier of the affected display.
		u64 display{};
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

	/// @brief Owning variant of supported native and application payloads.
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
		PowerStateChanged, WindowPropertiesChanged>;
	/// @brief Routing identities and publication metadata for native events.
	struct EventMetadata {
		WindowId			  window{};
		DeviceId			  device{};
		bool				  synthetic{};
		core::time::TimePoint timestamp{};
		u64					  sequence{};
	};

	using Event		 = core::events::Event<Payload, EventMetadata>;
	using EventQueue = core::events::EventQueue<Event>;

	inline Category category(const Event &event) {
		return std::visit([](const auto &payload) { return payload.category; },
						  event.payload);
	}

	/// @brief Combine compatible motion, resize and scroll samples.
	bool coalesceEvents(const Event &previous, Event &incoming);

	/// @brief Monotonic time expressed as a duration for platform deadlines.
	inline Nanoseconds eventTime() noexcept {
		return std::chrono::duration_cast<Nanoseconds>(
			core::time::now().time_since_epoch());
	}

	enum class Stage {
		Filter,
		Ui,
		Application,
		Game,
		filter		= Filter,
		ui			= Ui,
		application = Application,
		game		= Game,
	};

	struct Filter {
		Stage					stage = Stage::Application;
		std::optional<Category> category;
		std::optional<WindowId> window;
		std::optional<DeviceId> device;
	};

	/// @brief Apply native stage, filtering and cancellation rules on dispatch.
	class Dispatcher {
		core::events::Dispatcher<Event> dispatcher;

	  public:
		template<typename T = Event, typename F>
		[[nodiscard]] Subscription subscribe(F &&callback, Filter filter = {}) {
			return dispatcher.subscribe<T>(
				std::forward<F>(callback),
				{static_cast<int>(filter.stage), [filter](const Event &event) {
					 const auto &metadata = event.metadata;
					 return (!filter.window ||
							 *filter.window == metadata.window) &&
							(!filter.device ||
							 *filter.device == metadata.device) &&
							(!filter.category ||
							 *filter.category == category(event));
				 }});
		}

		[[nodiscard]] Subscription subscribeAll(
			std::function<void(const Event &, DispatchContext &)> callback,
			Filter												  filter = {}) {
			if (!callback)
				return {};
			return subscribe(std::move(callback), filter);
		}

		std::optional<DispatchContext> dispatch(const Event &event,
												bool allowClose = false) {
			return dispatcher.tryDispatch(
				event, allowClose && event.is<WindowCloseRequested>());
		}

		void clear() {
			dispatcher.clear();
		}

		void shutdown() {
			dispatcher.shutdown();
		}
	};
} // namespace ladybyte::app
