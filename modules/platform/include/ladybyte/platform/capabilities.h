#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

// Xlib defines None as a macro. Preserve the caller's macro after this header.
#pragma push_macro("None")
#undef None

namespace ladybyte::platform {
	namespace detail {
		struct CapabilityRegistry;
	}

	/// @brief Platform-wide functionality that a Ladybyte backend can provide.
	enum class PlatformCapability : std::uint16_t {
		// Window management
		MultipleWindows,        ///< Create multiple windows concurrently.
		WindowPositioning,      ///< Observe or control native window position.
		WindowResizing,         ///< Observe or control logical window size.
		WindowTransparency,     ///< Toggle a transparent window background.
		WindowOpacity,          ///< Set whole-window opacity.
		WindowMinimization,     ///< Platform support for window minimization.
		WindowMaximization,     ///< Platform support for window maximization.
		WindowFullscreen,       ///< Platform support for window fullscreen.
		AlwaysOnTop,            ///< Platform support for always on top.
		ServerSideDecorations,  ///< Control native window chrome.
		ClientSideDecorations,  ///< Draw window chrome through the client
		                        ///< backend.
		PictureInPicture,       ///< Platform support for picture in picture.

		// Display and monitors
		MonitorEnumeration,       ///< Platform support for monitor enumeration.
		MonitorHotplug,           ///< Receive display connection and disconnection
		                          ///< events.
		MonitorModeSwitching,     ///< Platform support for monitor mode switching.
		MonitorWorkArea,          ///< Platform support for monitor work area.
		HighDPI,                  ///< Track display scale and scale the framebuffer.
		VariableRefreshRate,      ///< Platform support for variable refresh rate.
		ScreenOrientation,        ///< Platform support for screen orientation.
		ScreenOrientationLock,    ///< Platform support for screen orientation
		                          ///< lock.
		SafeAreaInsets,           ///< Platform support for safe area insets.
		DisplayCutouts,           ///< Platform support for display cutouts.
		ScreenBrightnessControl,  ///< Platform support for screen brightness
		                          ///< control.
		ScreenWakeLock,           ///< Platform support for screen wake lock.
		ScreenCapture,            ///< Platform support for screen capture.
		ExternalDisplays,         ///< Platform support for external displays.

		// Mouse and pointer
		GlobalCursorPosition,  ///< Platform support for global cursor position.
		CursorWarping,         ///< Platform support for cursor warping.
		CursorConfinement,     ///< Platform support for cursor confinement.
		CursorLock,            ///< Platform support for cursor lock.
		CustomCursor,          ///< Platform support for custom cursor.
		CursorVisibility,      ///< Platform support for cursor visibility.
		RawMouseInput,         ///< Receive relative mouse motion from the backend.
		PointerCapture,        ///< Platform support for pointer capture.
		PointerHover,          ///< Receive pointer movement without a button press.

		// Keyboard and text input
		PhysicalKeyboard,         ///< Receive key events from the keyboard backend.
		VirtualKeyboard,          ///< Use the host on-screen keyboard.
		VirtualKeyboardControl,   ///< Request that the on-screen keyboard show or
		                          ///< hide.
		VirtualKeyboardGeometry,  ///< Platform support for virtual keyboard
		                          ///< geometry.
		TextInput,                ///< Platform support for text input.
		TextComposition,          ///< Platform support for text composition.
		KeyboardLayout,           ///< Observe or query keyboard layout information.
		KeyboardLock,             ///< Platform support for keyboard lock.
		GlobalShortcuts,          ///< Platform support for global shortcuts.
		SystemShortcuts,          ///< Platform support for system shortcuts.

		// Touch
		TouchInput,              ///< Platform support for touch input.
		MultiTouch,              ///< Platform support for multi touch.
		TouchPressure,           ///< Platform support for touch pressure.
		TouchContactArea,        ///< Platform support for touch contact area.
		TouchDeviceEnumeration,  ///< Platform support for touch device
		                         ///< enumeration.
		TouchpadInput,           ///< Platform support for touchpad input.

		// Stylus
		StylusInput,     ///< Platform support for stylus input.
		StylusPressure,  ///< Platform support for stylus pressure.
		StylusTilt,      ///< Platform support for stylus tilt.
		StylusRotation,  ///< Platform support for stylus rotation.
		StylusHover,     ///< Platform support for stylus hover.
		StylusEraser,    ///< Platform support for stylus eraser.

		// Controllers
		GamepadInput,      ///< Platform support for gamepad input.
		GamepadHotplug,    ///< Platform support for gamepad hotplug.
		GamepadVibration,  ///< Platform support for gamepad vibration.
		GamepadMotion,     ///< Platform support for gamepad motion.
		GamepadTouchpad,   ///< Platform support for gamepad touchpad.
		JoystickInput,     ///< Platform support for joystick input.

		// Sensors
		Accelerometer,             ///< Platform support for accelerometer.
		Gyroscope,                 ///< Platform support for gyroscope.
		Magnetometer,              ///< Platform support for magnetometer.
		GravitySensor,             ///< Platform support for gravity sensor.
		LinearAccelerationSensor,  ///< Platform support for linear acceleration
		                           ///< sensor.
		RotationVectorSensor,      ///< Platform support for rotation vector sensor.
		AmbientLightSensor,        ///< Platform support for ambient light sensor.
		ProximitySensor,           ///< Platform support for proximity sensor.
		Barometer,                 ///< Platform support for barometer.
		StepCounter,               ///< Platform support for step counter.
		DeviceOrientation,         ///< Platform support for device orientation.

		// Haptics
		Vibration,          ///< Platform support for vibration.
		VibrationPatterns,  ///< Platform support for vibration patterns.
		HapticFeedback,     ///< Platform support for haptic feedback.
		AdvancedHaptics,    ///< Platform support for advanced haptics.

		// Power and thermal management
		BatteryStatus,            ///< Platform support for battery status.
		BatteryChargingStatus,    ///< Platform support for battery charging
		                          ///< status.
		LowPowerMode,             ///< Platform support for low power mode.
		ThermalStatus,            ///< Platform support for thermal status.
		PowerStateNotifications,  ///< Platform support for power state
		                          ///< notifications.
		PreventSystemSleep,       ///< Platform support for prevent system sleep.
		BackgroundExecution,      ///< Platform support for background execution.

		// Application lifecycle
		ApplicationSuspension,        ///< Receive application suspension
		                              ///< notifications.
		ApplicationResumption,        ///< Receive application resumption
		                              ///< notifications.
		ApplicationVisibility,        ///< Receive foreground and background lifecycle
		                              ///< events.
		ApplicationActivation,        ///< Receive application activation and
		                              ///< deactivation events.
		MemoryPressureNotifications,  ///< Receive low-memory notifications from
		                              ///< the host.
		BackgroundTasks,              ///< Platform support for background tasks.
		StateRestoration,             ///< Platform support for state restoration.

		// Appearance and accessibility
		SystemTheme,                    ///< Platform support for system theme.
		SystemAccentColor,              ///< Platform support for system accent color.
		SystemLocale,                   ///< Platform support for system locale.
		SystemFontScale,                ///< Platform support for system font scale.
		HighContrastPreference,         ///< Platform support for high contrast
		                                ///< preference.
		ReducedMotionPreference,        ///< Platform support for reduced motion
		                                ///< preference.
		ReducedTransparencyPreference,  ///< Platform support for reduced
		                                ///< transparency preference.
		ScreenReader,                   ///< Platform support for screen reader.
		AccessibilityServices,          ///< Platform support for accessibility services.

		// System integration
		Clipboard,                ///< Platform support for clipboard.
		ClipboardRead,            ///< Platform support for clipboard read.
		ClipboardWrite,           ///< Platform support for clipboard write.
		ClipboardImages,          ///< Platform support for clipboard images.
		ClipboardFiles,           ///< Platform support for clipboard files.
		DragAndDrop,              ///< Platform support for drag and drop.
		FileDragAndDrop,          ///< Platform support for file drag and drop.
		NativeShare,              ///< Platform support for native share.
		OpenExternalURL,          ///< Platform support for open external URL.
		OpenExternalApplication,  ///< Platform support for open external
		                          ///< application.
		DeepLinks,                ///< Platform support for deep links.
		LocalNotifications,       ///< Platform support for local notifications.
		PushNotifications,        ///< Platform support for push notifications.
		ApplicationBadges,        ///< Platform support for application badges.
		SystemTray,               ///< Platform support for system tray.
		TaskbarProgress,          ///< Platform support for taskbar progress.
		AppShortcuts,             ///< Platform support for app shortcuts.
		NativeFilePicker,         ///< Platform support for native file picker.
		NativeDirectoryPicker,    ///< Platform support for native directory
		                          ///< picker.
		NativeSaveDialog,         ///< Platform support for native save dialog.
		NativeMessageDialog,      ///< Platform support for native message dialog.

		// Storage
		PersistentStorage,      ///< Platform support for persistent storage.
		TemporaryStorage,       ///< Platform support for temporary storage.
		SandboxedStorage,       ///< Platform support for sandboxed storage.
		ExternalStorage,        ///< Platform support for external storage.
		UserAccessibleStorage,  ///< Platform support for user accessible
		                        ///< storage.
		StorageQuota,           ///< Platform support for storage quota.

		// Connectivity
		NetworkStatus,  ///< Platform support for network status.
		NetworkType,    ///< Platform support for network type.
		Bluetooth,      ///< Platform support for bluetooth.
		BluetoothLE,    ///< Platform support for bluetooth LE.
		NFC,            ///< Platform support for NFC.
		USB,            ///< Platform support for USB.
		SerialPort,     ///< Platform support for serial port.
		HID,            ///< Platform support for HID.

		// Location
		Geolocation,            ///< Platform support for geolocation.
		BackgroundGeolocation,  ///< Platform support for background geolocation.
		Compass,                ///< Platform support for compass.

		// Media
		Camera,                  ///< Platform support for camera.
		CameraEnumeration,       ///< Platform support for camera enumeration.
		Microphone,              ///< Platform support for microphone.
		MicrophoneEnumeration,   ///< Platform support for microphone enumeration.
		AudioDeviceEnumeration,  ///< Platform support for audio device
		                         ///< enumeration.
		AudioDeviceHotplug,      ///< Platform support for audio device hotplug.
		AudioOutputSelection,    ///< Platform support for audio output selection.

		// Security
		RuntimePermissions,       ///< Platform support for runtime permissions.
		BiometricAuthentication,  ///< Platform support for biometric
		                          ///< authentication.
		SecureStorage,            ///< Platform support for secure storage.

		// Execution environment
		Multithreading,            ///< Platform support for multithreading.
		SharedMemory,              ///< Platform support for shared memory.
		SIMD,                      ///< Platform support for SIMD.
		HighResolutionTimer,       ///< Platform support for high resolution timer.
		HardwareConcurrencyQuery,  ///< Platform support for hardware concurrency
		                           ///< query.

		// Web integration
		BrowserNavigation,        ///< Platform support for browser navigation.
		BrowserHistory,           ///< Platform support for browser history.
		BrowserDownloads,         ///< Platform support for browser downloads.
		BrowserStorage,           ///< Platform support for browser storage.
		BrowserVisibility,        ///< Receive browser document visibility events.
		ServiceWorkers,           ///< Platform support for service workers.
		OfflineExecution,         ///< Platform support for offline execution.
		ApplicationInstallation,  ///< Platform support for application
		                          ///< installation.
		UserActivationQuery,      ///< Platform support for user activation query.

		PrimaryDisplay,  ///< Query the primary display identity where defined.
		Count            ///< Sentinel. Queries return Unsupported for this value.
	};

	/// @brief Extent of the functionality implemented and available.
	enum class CapabilitySupport : std::uint8_t {
		Unsupported,  ///< No available backend path.
		Partial,      ///< A restricted subset or host-dependent path.
		Supported     ///< The backend implements the capability.
	};

	/// @brief Prerequisites for use, independent of their current fulfillment.
	enum class CapabilityRequirement : std::uint16_t {
		None = 0,                      ///< No additional prerequisite flags.
		Permission = 1 << 0,           ///< The relevant permission must be granted.
		UserActivation = 1 << 1,       ///< An eligible user gesture is required.
		SecureContext = 1 << 2,        ///< A secure browser context is required.
		Foreground = 1 << 3,           ///< The application or document must be in the foreground.
		Fullscreen = 1 << 4,           ///< The surface must be fullscreen.
		CrossOriginIsolation = 1 << 5  ///< The browser document must be cross-origin isolated.
	};

	/// @brief Combine prerequisite flags.
	/// @param a First flag set.
	/// @param b Second flag set.
	/// @return The resulting flag set.
	constexpr CapabilityRequirement operator|(CapabilityRequirement a,
	                                          CapabilityRequirement b) noexcept {
		return static_cast<CapabilityRequirement>(static_cast<std::uint16_t>(a) |
		                                          static_cast<std::uint16_t>(b));
	}

	/// @brief Find flags present in both operands.
	/// @param a First flag set.
	/// @param b Second flag set.
	/// @return The resulting flag set.
	constexpr CapabilityRequirement operator&(CapabilityRequirement a,
	                                          CapabilityRequirement b) noexcept {
		return static_cast<CapabilityRequirement>(static_cast<std::uint16_t>(a) &
		                                          static_cast<std::uint16_t>(b));
	}

	/// @brief Add prerequisites to a flag set.
	/// @param a First flag set.
	/// @param b Second flag set.
	/// @return The resulting flag set.
	constexpr CapabilityRequirement& operator|=(CapabilityRequirement& a,
	                                            CapabilityRequirement b) noexcept {
		return a = a | b;
	}

	/// @brief Keep only prerequisites present in both operands.
	/// @param a First flag set.
	/// @param b Second flag set.
	/// @return The resulting flag set.
	constexpr CapabilityRequirement& operator&=(CapabilityRequirement& a,
	                                            CapabilityRequirement b) noexcept {
		return a = a & b;
	}

	/// @brief Support and prerequisites for one platform capability.
	struct CapabilityInfo {
		/// @brief Effective level of backend support.
		CapabilitySupport support = CapabilitySupport::Unsupported;
		/// @brief Prerequisites for using the capability.
		CapabilityRequirement requirements = CapabilityRequirement::None;
	};

	/// @brief Read-only, value-owned record of platform capability information.
	class PlatformCapabilitySnapshot {
	public:
		/// @param capability Capability to query.
		/// @return Support and prerequisites, or a default record for an
		/// invalid value.
		[[nodiscard]] constexpr CapabilityInfo get(PlatformCapability capability) const noexcept {
			const auto index = static_cast<std::size_t>(capability);
			return index < entries.size() ? entries[index] : CapabilityInfo{};
		}

		/// @param capability Capability to query.
		/// @return Whether at least partial support is available.
		[[nodiscard]] constexpr bool supports(PlatformCapability capability) const noexcept {
			return get(capability).support != CapabilitySupport::Unsupported;
		}

		/// @param capability Capability to query.
		/// @return Whether the support level is Supported.
		[[nodiscard]] constexpr bool fully_supports(PlatformCapability capability) const noexcept {
			return get(capability).support == CapabilitySupport::Supported;
		}

	private:
		friend struct detail::CapabilityRegistry;
		using Entries =
		    std::array<CapabilityInfo, static_cast<std::size_t>(PlatformCapability::Count)>;
		Entries entries = [] {
			Entries result{};
			result.fill(CapabilityInfo{});
			return result;
		}();
	};
}  // namespace ladybyte::platform

#pragma pop_macro("None")
