/// @file
/// @brief Native window, input and application events.
#pragma once
#include <ladybyte/core/events/event_queue.h>
#include <ladybyte/graphics/geometry.h>
#include <ladybyte/platform/identity.h>

#include <string>
#include <vector>

namespace ladybyte::platform {
	/// @brief Single-precision alias imported from Core.
	using core::f32;
	/// @brief Double-precision alias imported from Core.
	using core::f64;
	/// @brief Signed 64-bit alias imported from Core.
	using core::i64;
	/// @brief Unsigned 64-bit alias imported from Core.
	using core::u64;
	/// @brief Core result of submitting an event to a queue.
	using core::events::Publication;
	/// @brief Core interface used to wake a native event wait.
	using core::events::WakeTarget;
	/// @brief Core monotonic duration used for event timing and deadlines.
	using core::time::Nanoseconds;

	/// @brief Insets from each client edge, in logical units.
	struct Insets {
		/// @brief Distance inward from the left edge.
		f64 left{};
		/// @brief Distance inward from the top edge.
		f64 top{};
		/// @brief Distance inward from the right edge.
		f64 right{};
		/// @brief Distance inward from the bottom edge.
		f64 bottom{};
	};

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
		/// @brief Scroll displacement measured in pixels.
		Pixels,
		// Transitional spellings.
		/// @brief Compatibility spelling of Lines.
		lines = Lines,
		/// @brief Compatibility spelling of Pixels.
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
		/// @brief Compatibility spelling of Left.
		left = Left,
		/// @brief Compatibility spelling of Middle.
		middle = Middle,
		/// @brief Compatibility spelling of Right.
		right = Right,
		/// @brief Compatibility spelling of Back.
		back = Back,
		/// @brief Compatibility spelling of Forward.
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
		/// @brief Compatibility spelling of Shift.
		shift = Shift,
		/// @brief Compatibility spelling of Control.
		control = Control,
		/// @brief Compatibility spelling of Alt.
		alt = Alt,
		/// @brief Compatibility spelling of Super.
		super = Super,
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
		/// @brief Compatibility spelling of LeftX.
		leftX = LeftX,
		/// @brief Compatibility spelling of LeftY.
		leftY = LeftY,
		/// @brief Compatibility spelling of RightX.
		rightX = RightX,
		/// @brief Compatibility spelling of RightY.
		rightY = RightY,
		/// @brief Compatibility spelling of LeftTrigger.
		leftTrigger = LeftTrigger,
		/// @brief Compatibility spelling of RightTrigger.
		rightTrigger = RightTrigger,
	};

	/// @brief Graphics coordinate pair used for position and deltas.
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
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Window;
		/// @brief Native visibility flag.
		std::optional<bool> visible;
		/// @brief Native fullscreen flag.
		std::optional<bool> fullscreen;
		/// @brief Whether native resizing is enabled.
		std::optional<bool> resizable;
		/// @brief Whether native decorations are enabled.
		std::optional<bool> decorated;
		/// @brief Native occlusion flag.
		std::optional<bool> occluded;
		/// @brief Whether the window is topmost.
		std::optional<bool> alwaysOnTop;
		/// @brief Native activation flag.
		std::optional<bool> active;
		/// @brief Native modality flag.
		std::optional<bool> modal;
		/// @brief Whether native transparency is enabled.
		std::optional<bool> transparent;
		/// @brief Host display identity.
		std::optional<DisplayId> displayId;
		/// @brief Insets in logical client units.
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
		/// @brief Runtime identity of the touch contact.
		TouchId contact{};
		/// @brief Contact or pointer position in logical client units.
		Point position{};
	};

	/// @brief An active contact changed position.
	struct TouchMoved {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Touch;
		/// @brief Runtime identity of the touch contact.
		TouchId contact{};
		/// @brief Contact or pointer position in logical client units.
		Point position{};
	};

	/// @brief A contact ended normally.
	struct TouchEnded {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Touch;
		/// @brief Runtime identity of the touch contact.
		TouchId contact{};
		/// @brief Contact or pointer position in logical client units.
		Point position{};
	};

	/// @brief A contact ended without completing its gesture.
	struct TouchCancelled {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Touch;
		/// @brief Runtime identity of the touch contact.
		TouchId contact{};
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
	/// @brief Severity supplied by a native memory-pressure source.
	enum class MemoryPressureLevel : core::u8 {
		Unknown,   ///< The host supplied no severity.
		Warning,   ///< The host asks applications to reduce cached memory.
		Critical,  ///< The host reported critical memory pressure.
	};

	/// @brief The host requested that applications reduce memory use.
	struct ApplicationLowMemory {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Application;
		/// @brief Memory pressure level reported by the host.
		MemoryPressureLevel level{};
	};

	/// @brief A presentation surface became available for a window.
	struct SurfaceCreated {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Surface;
		/// @brief Identity of this presentation instance.
		SurfaceId surface{};
	};

	/// @brief A window lost its presentation surface and may later regain it.
	struct SurfaceDestroyed {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Surface;
		/// @brief Identity of this presentation instance.
		SurfaceId surface{};
	};

	/// @brief The native surface changed pixel dimensions.
	struct SurfaceResized {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Surface;
		/// @brief Drawable width in pixels.
		int width{};
		/// @brief Drawable height in pixels.
		int height{};
		/// @brief Identity of this presentation instance.
		SurfaceId surface{};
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
		/// @brief Runtime identity of the new display.
		DisplayId display{};
	};

	/// @brief A display was removed from the host configuration.
	struct DisplayDisconnected {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::System;
		/// @brief Runtime identity of the removed display.
		DisplayId display{};
	};

	/// @brief A connected display changed configuration.
	struct DisplayConfigurationChanged {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::System;
		/// @brief Runtime identity of the affected display.
		DisplayId display{};
	};
	/// @brief Application appearance preference reported by the host.
	enum class SystemTheme : core::u8 {
		Unknown,  ///< The preference was unavailable.
		Light,    ///< The host prefers a light appearance.
		Dark,     ///< The host prefers a dark appearance.
	};

	/// @brief System appearance changed. Refresh theme-dependent resources.
	struct ThemeChanged {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::System;
		/// @brief Preference reported before this change.
		SystemTheme previousTheme{};
		/// @brief Preference reported after this change.
		SystemTheme theme{};
	};

	/// @brief The host reported a change in power state.
	struct PowerStateChanged {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::System;
	};

	/// @brief The host is preparing to suspend the application.
	struct ApplicationSuspending {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Application;
	};

	/// @brief A pen moved within the input target.
	struct PenMoved {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Mouse;
		/// @brief Position in logical client units.
		Point position{};
		/// @brief Normalized pressure, where available.
		f32 pressure{};
	};

	/// @brief A pen began contact with the input surface.
	struct PenPressed {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Mouse;
		/// @brief Position in logical client units.
		Point position{};
		/// @brief Normalized pressure, where available.
		f32 pressure{};
	};

	/// @brief A pen ended contact with the input surface.
	struct PenReleased {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Mouse;
		/// @brief Position in logical client units.
		Point position{};
	};

	/// @brief A pen entered the digitizer detection range.
	struct PenProximityEntered {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Mouse;
	};

	/// @brief A pen left the digitizer detection range.
	struct PenProximityLeft {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Mouse;
	};

	/// @brief The host changed the orientation of a display.
	struct DisplayOrientationChanged {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::System;
		/// @brief Identity of the affected display.
		DisplayId display{};
		/// @brief Clockwise rotation in degrees from the natural orientation.
		std::optional<int> rotationDegrees;
	};
	/// @brief Host classification of an independently identified input device.
	enum class DeviceType : core::u8 {
		Unknown,   ///< The host supplied no known device classification.
		Keyboard,  ///< The device provides keyboard input.
		Mouse,     ///< The device provides mouse input.
		Touch,     ///< The device provides touchscreen or touchpad input.
		Pen,       ///< The device provides stylus input.
		Gamepad,   ///< The device provides game controller input.
	};

	/// @brief An independently identified input device became available.
	/// @details The affected device is identified by EventMetadata::device.
	struct DeviceConnected {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::System;
		/// @brief Classification supplied by the host.
		DeviceType deviceType{};
	};

	/// @brief An independently identified input device was removed.
	/// @details The affected device is identified by EventMetadata::device.
	struct DeviceDisconnected {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::System;
		/// @brief Classification supplied by the host.
		DeviceType deviceType{};
	};

	/// @brief An independently identified input device changed configuration.
	/// @details The affected device is identified by EventMetadata::device.
	struct DeviceChanged {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::System;
		/// @brief Classification supplied by the host.
		DeviceType deviceType{};
	};

	/// @brief The host changed its locale configuration.
	struct SystemLocaleChanged {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::System;
	};

	/// @brief The host changed platform settings.
	struct SystemSettingsChanged {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::System;
	};

	/// @brief The host changed accessibility settings.
	struct SystemAccessibilityChanged {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::System;
	};

	/// @brief The host changed the wall clock or its configuration.
	struct SystemTimeChanged {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::System;
	};

	/// @brief The host switched its power source.
	struct PowerSourceChanged {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::System;
	};

	/// @brief The host is preparing to suspend the system.
	struct SystemSuspending {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::System;
	};

	/// @brief The host has resumed system execution.
	struct SystemResumed {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::System;
	};

	/// @brief The host requested that files be opened.
	struct FileOpenRequested {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Application;
		/// @brief Owned paths supplied by the host.
		std::vector<std::string> paths{};
	};

	/// @brief The host requested that a URL be opened.
	struct UrlOpenRequested {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Application;
		/// @brief Owned URL supplied by the host.
		std::string url{};
	};

	/// @brief The host reported a change to the clipboard.
	struct ClipboardChanged {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::System;
	};

	/// @brief The host invalidated a window and requested repaint.
	struct WindowRedrawRequested {
		/// @brief Routing group used by category filters.
		static constexpr Category category = Category::Window;
	};

	/// @brief Owning variant of supported native and application payloads.
	using Payload = std::variant<WindowCreated,
	                             WindowDestroyed,
	                             WindowCloseRequested,
	                             WindowResized,
	                             WindowMoved,
	                             WindowFocused,
	                             WindowUnfocused,
	                             WindowMinimized,
	                             WindowMaximized,
	                             WindowRestored,
	                             WindowScaleChanged,
	                             FramebufferResized,
	                             KeyPressed,
	                             KeyReleased,
	                             KeyRepeated,
	                             KeyboardLayoutChanged,
	                             MouseButtonPressed,
	                             MouseButtonReleased,
	                             MouseMoved,
	                             MouseScrolled,
	                             MouseEntered,
	                             MouseLeft,
	                             MouseCaptureLost,
	                             TouchStarted,
	                             TouchMoved,
	                             TouchEnded,
	                             TouchCancelled,
	                             GamepadConnected,
	                             GamepadDisconnected,
	                             GamepadButtonPressed,
	                             GamepadButtonReleased,
	                             GamepadAxisChanged,
	                             TextInput,
	                             TextCompositionStarted,
	                             TextCompositionUpdated,
	                             TextCompositionEnded,
	                             TextCompositionCancelled,
	                             ApplicationStarted,
	                             ApplicationQuitRequested,
	                             ApplicationActivated,
	                             ApplicationDeactivated,
	                             ApplicationSuspended,
	                             ApplicationResumed,
	                             ApplicationEnteredBackground,
	                             ApplicationEnteredForeground,
	                             ApplicationLowMemory,
	                             SurfaceCreated,
	                             SurfaceDestroyed,
	                             SurfaceResized,
	                             FilesDropped,
	                             DisplayConnected,
	                             DisplayDisconnected,
	                             DisplayConfigurationChanged,
	                             ThemeChanged,
	                             PowerStateChanged,
	                             WindowPropertiesChanged,
	                             ApplicationSuspending,
	                             PenMoved,
	                             PenPressed,
	                             PenReleased,
	                             PenProximityEntered,
	                             PenProximityLeft,
	                             DisplayOrientationChanged,
	                             DeviceConnected,
	                             DeviceDisconnected,
	                             DeviceChanged,
	                             SystemLocaleChanged,
	                             SystemSettingsChanged,
	                             SystemAccessibilityChanged,
	                             SystemTimeChanged,
	                             PowerSourceChanged,
	                             SystemSuspending,
	                             SystemResumed,
	                             FileOpenRequested,
	                             UrlOpenRequested,
	                             ClipboardChanged,
	                             WindowRedrawRequested>;
	/// @brief Primary routing destination, independent of the payload category.
	enum class EventScope : core::u8 {
		Platform,     ///< Host-wide notifications and changes.
		Application,  ///< Application lifecycle transitions and requests.
		Window,       ///< A specific platform window or its input target.
		Device,       ///< An independently identified input device.
	};

	/// @brief Event kind derived from the active payload. Values are stable
	/// when new payload alternatives are appended.
	enum class EventType : core::u16 {
		/// @brief Empty or invalid event payload.
		Unknown,
		/// @brief Event carrying a WindowCreated payload.
		WindowCreated,
		/// @brief Event carrying a WindowDestroyed payload.
		WindowDestroyed,
		/// @brief Event carrying a WindowCloseRequested payload.
		WindowCloseRequested,
		/// @brief Event carrying a WindowResized payload.
		WindowResized,
		/// @brief Event carrying a WindowMoved payload.
		WindowMoved,
		/// @brief Event carrying a WindowFocused payload.
		WindowFocused,
		/// @brief Event carrying a WindowUnfocused payload.
		WindowUnfocused,
		/// @brief Event carrying a WindowMinimized payload.
		WindowMinimized,
		/// @brief Event carrying a WindowMaximized payload.
		WindowMaximized,
		/// @brief Event carrying a WindowRestored payload.
		WindowRestored,
		/// @brief Event carrying a WindowScaleChanged payload.
		WindowScaleChanged,
		/// @brief Event carrying a FramebufferResized payload.
		FramebufferResized,
		/// @brief Event carrying a KeyPressed payload.
		KeyPressed,
		/// @brief Event carrying a KeyReleased payload.
		KeyReleased,
		/// @brief Event carrying a KeyRepeated payload.
		KeyRepeated,
		/// @brief Event carrying a KeyboardLayoutChanged payload.
		KeyboardLayoutChanged,
		/// @brief Event carrying a MouseButtonPressed payload.
		MouseButtonPressed,
		/// @brief Event carrying a MouseButtonReleased payload.
		MouseButtonReleased,
		/// @brief Event carrying a MouseMoved payload.
		MouseMoved,
		/// @brief Event carrying a MouseScrolled payload.
		MouseScrolled,
		/// @brief Event carrying a MouseEntered payload.
		MouseEntered,
		/// @brief Event carrying a MouseLeft payload.
		MouseLeft,
		/// @brief Event carrying a MouseCaptureLost payload.
		MouseCaptureLost,
		/// @brief Event carrying a TouchStarted payload.
		TouchStarted,
		/// @brief Event carrying a TouchMoved payload.
		TouchMoved,
		/// @brief Event carrying a TouchEnded payload.
		TouchEnded,
		/// @brief Event carrying a TouchCancelled payload.
		TouchCancelled,
		/// @brief Event carrying a GamepadConnected payload.
		GamepadConnected,
		/// @brief Event carrying a GamepadDisconnected payload.
		GamepadDisconnected,
		/// @brief Event carrying a GamepadButtonPressed payload.
		GamepadButtonPressed,
		/// @brief Event carrying a GamepadButtonReleased payload.
		GamepadButtonReleased,
		/// @brief Event carrying a GamepadAxisChanged payload.
		GamepadAxisChanged,
		/// @brief Event carrying a TextInput payload.
		TextInput,
		/// @brief Event carrying a TextCompositionStarted payload.
		TextCompositionStarted,
		/// @brief Event carrying a TextCompositionUpdated payload.
		TextCompositionUpdated,
		/// @brief Event carrying a TextCompositionEnded payload.
		TextCompositionEnded,
		/// @brief Event carrying a TextCompositionCancelled payload.
		TextCompositionCancelled,
		/// @brief Event carrying a ApplicationStarted payload.
		ApplicationStarted,
		/// @brief Event carrying a ApplicationQuitRequested payload.
		ApplicationQuitRequested,
		/// @brief Event carrying a ApplicationActivated payload.
		ApplicationActivated,
		/// @brief Event carrying a ApplicationDeactivated payload.
		ApplicationDeactivated,
		/// @brief Event carrying a ApplicationSuspended payload.
		ApplicationSuspended,
		/// @brief Event carrying a ApplicationResumed payload.
		ApplicationResumed,
		/// @brief Event carrying a ApplicationEnteredBackground payload.
		ApplicationEnteredBackground,
		/// @brief Event carrying a ApplicationEnteredForeground payload.
		ApplicationEnteredForeground,
		/// @brief Event carrying a ApplicationLowMemory payload.
		ApplicationLowMemory,
		/// @brief Event carrying a SurfaceCreated payload.
		SurfaceCreated,
		/// @brief Event carrying a SurfaceDestroyed payload.
		SurfaceDestroyed,
		/// @brief Event carrying a SurfaceResized payload.
		SurfaceResized,
		/// @brief Event carrying a FilesDropped payload.
		FilesDropped,
		/// @brief Event carrying a DisplayConnected payload.
		DisplayConnected,
		/// @brief Event carrying a DisplayDisconnected payload.
		DisplayDisconnected,
		/// @brief Event carrying a DisplayConfigurationChanged payload.
		DisplayConfigurationChanged,
		/// @brief Event carrying a ThemeChanged payload.
		ThemeChanged,
		/// @brief Event carrying a PowerStateChanged payload.
		PowerStateChanged,
		/// @brief Event carrying a WindowPropertiesChanged payload.
		WindowPropertiesChanged,
		/// @brief Event carrying a ApplicationSuspending payload.
		ApplicationSuspending,
		/// @brief Event carrying a PenMoved payload.
		PenMoved,
		/// @brief Event carrying a PenPressed payload.
		PenPressed,
		/// @brief Event carrying a PenReleased payload.
		PenReleased,
		/// @brief Event carrying a PenProximityEntered payload.
		PenProximityEntered,
		/// @brief Event carrying a PenProximityLeft payload.
		PenProximityLeft,
		/// @brief Event carrying a DisplayOrientationChanged payload.
		DisplayOrientationChanged,
		/// @brief Event carrying a DeviceConnected payload.
		DeviceConnected,
		/// @brief Event carrying a DeviceDisconnected payload.
		DeviceDisconnected,
		/// @brief Event carrying a DeviceChanged payload.
		DeviceChanged,
		/// @brief Event carrying a SystemLocaleChanged payload.
		SystemLocaleChanged,
		/// @brief Event carrying a SystemSettingsChanged payload.
		SystemSettingsChanged,
		/// @brief Event carrying a SystemAccessibilityChanged payload.
		SystemAccessibilityChanged,
		/// @brief Event carrying a SystemTimeChanged payload.
		SystemTimeChanged,
		/// @brief Event carrying a PowerSourceChanged payload.
		PowerSourceChanged,
		/// @brief Event carrying a SystemSuspending payload.
		SystemSuspending,
		/// @brief Event carrying a SystemResumed payload.
		SystemResumed,
		/// @brief Event carrying a FileOpenRequested payload.
		FileOpenRequested,
		/// @brief Event carrying a UrlOpenRequested payload.
		UrlOpenRequested,
		/// @brief Event carrying a ClipboardChanged payload.
		ClipboardChanged,
		/// @brief Event carrying a WindowRedrawRequested payload.
		WindowRedrawRequested,
	};

	static_assert(static_cast<core::u16>(EventType::WindowRedrawRequested) ==
	              std::variant_size_v<Payload>);

	/// @brief Routing identities and publication metadata for native events.
	struct EventMetadata {
		/// @brief Target window, with zero used for application-wide events.
		WindowId window{};
		/// @brief Runtime identity of the input device, invalid when unknown.
		DeviceId device{};
		/// @brief True when the publisher marks the event as synthetic.
		bool synthetic{};
		/// @brief Monotonic Core steady-clock time, stamped on publication when
		/// unset.
		core::time::TimePoint timestamp{};
		/// @brief Queue sequence number assigned at publication.
		u64 sequence{};
		/// @brief Presentation instance for surface lifecycle and resize
		/// events.
		SurfaceId surface{};
	};

	/// @brief Owning Core event specialized for Platform payloads and metadata.
	using Event = core::events::Event<Payload, EventMetadata>;
	/// @brief Concurrent Core queue specialized for Platform events.
	using EventQueue = core::events::EventQueue<Event>;

	/// @brief Classify the currently held payload.
	/// @param event Event to inspect.
	/// @return Routing category of the active alternative.
	inline Category category(const Event& event) {
		return std::visit(
		    [](const auto& payload) {
			    return payload.category;
		    },
		    event.payload);
	}

	/// @brief Get the kind corresponding to an event's owning payload.
	/// @param event An owning event envelope.
	/// @return The normalized event kind.
	inline EventType type(const Event& event) noexcept {
		return event.payload.valueless_by_exception()
		           ? EventType::Unknown
				   : static_cast<EventType>(event.payload.index() + 1);
	}

	/// @brief Get the primary routing destination for an event.
	/// @param event An owning event envelope.
	/// @return The event's primary routing scope.
	inline EventScope scope(const Event& event) noexcept {
		if (event.payload.valueless_by_exception()) {
			return EventScope::Platform;
		}
		const auto group = category(event);
		if (group == Category::Application) {
			return EventScope::Application;
		}
		if (group == Category::Gamepad || event.is<DeviceConnected>() ||
		    event.is<DeviceDisconnected>() || event.is<DeviceChanged>()) {
			return EventScope::Device;
		}
		if (group == Category::System && !event.is<FilesDropped>()) {
			return EventScope::Platform;
		}
		if (event.metadata.window) {
			return EventScope::Window;
		}
		return event.metadata.device ? EventScope::Device : EventScope::Platform;
	}

	/// @brief Combine compatible motion, resize and scroll samples.
	/// @param previous Tail event already waiting in the queue.
	/// @param incoming New event, updated with accumulated deltas on a merge.
	/// @return True when the incoming event can replace the tail.
	bool coalesceEvents(const Event& previous, Event& incoming);

	/// @brief Monotonic time expressed as a duration for platform deadlines.
	/// @return Nanoseconds since the monotonic clock epoch.
	inline Nanoseconds eventTime() noexcept {
		return std::chrono::duration_cast<Nanoseconds>(core::time::now().time_since_epoch());
	}

}  // namespace ladybyte::platform
