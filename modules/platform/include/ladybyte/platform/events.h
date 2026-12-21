#pragma once

#include <ladybyte/core/events/event.h>
#include <ladybyte/platform/window_decoration.h>
#include <ladybyte/platform/window_id.h>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace ladybyte::platform {
  // A zero window ID means that SDL supplied no target.
  /// Base notification with nanosecond timestamp, target ID and native SDL type.
  struct PlatformEvent : core::Event {
      std::uint64_t timestampNs = 0;
      WindowId windowId{};
      std::uint32_t nativeType = 0;
  };

  /// Broadcast request. The application decides whether to exit.
  struct QuitEvent final : PlatformEvent {};

  struct TerminatingEvent final : PlatformEvent {};

  struct LowMemoryEvent final : PlatformEvent {};

  struct WillEnterBackgroundEvent final : PlatformEvent {};

  struct DidEnterBackgroundEvent final : PlatformEvent {};

  struct WillEnterForegroundEvent final : PlatformEvent {};

  struct DidEnterForegroundEvent final : PlatformEvent {};

  struct LocaleChangedEvent final : PlatformEvent {};

  struct SystemThemeChangedEvent final : PlatformEvent {};

  struct KeymapChangedEvent final : PlatformEvent {};

  struct ScreenKeyboardShownEvent final : PlatformEvent {};

  struct ScreenKeyboardHiddenEvent final : PlatformEvent {};

  /// Display ID and native detail fields supplied by SDL.
  struct DisplayEvent : PlatformEvent {
      std::uint32_t displayId{};
      std::int32_t data1{}, data2{};
  };

  struct DisplayOrientationEvent final : DisplayEvent {
      int orientation{};
  };

  struct DisplayAddedEvent final : DisplayEvent {};

  struct DisplayRemovedEvent final : DisplayEvent {};

  struct DisplayMovedEvent final : DisplayEvent {};

  struct DisplayDesktopModeChangedEvent final : DisplayEvent {};

  struct DisplayCurrentModeChangedEvent final : DisplayEvent {};

  struct DisplayContentScaleChangedEvent final : DisplayEvent {};

  struct DisplayUsableBoundsChangedEvent final : DisplayEvent {};

  /// Base for window changes. Interpret detail fields according to the concrete event.
  struct WindowEvent : PlatformEvent {
      std::int32_t data1{}, data2{};
  };

  struct WindowShownEvent final : WindowEvent {};

  struct WindowHiddenEvent final : WindowEvent {};

  struct WindowExposedEvent final : WindowEvent {
      bool liveResize{};
  };

  struct WindowMovedEvent final : WindowEvent {
      std::int32_t x{}, y{};
  };

  /// Logical window dimensions after resize.
  struct WindowResizedEvent final : WindowEvent {
      std::int32_t width{}, height{};
  };

  /// Drawable pixel extent, which can differ from logical size.
  struct WindowPixelSizeChangedEvent final : WindowEvent {
      std::int32_t width{}, height{};
  };

  struct WindowMetalViewResizedEvent final : WindowEvent {};

  struct WindowMinimizedEvent final : WindowEvent {};

  struct WindowMaximizedEvent final : WindowEvent {};

  struct WindowRestoredEvent final : WindowEvent {};

  struct WindowMouseEnterEvent final : WindowEvent {};

  struct WindowMouseLeaveEvent final : WindowEvent {};

  struct WindowFocusGainedEvent final : WindowEvent {};

  struct WindowFocusLostEvent final : WindowEvent {};

  /// Native close notification delivered before deferred removal.
  struct WindowCloseRequestedEvent final : WindowEvent {
      /// Suppress automatic removal for this native request during synchronous dispatch.
      void cancel() const noexcept {
        cancelled_ = true;
      }

      bool cancelled() const noexcept {
        return cancelled_;
      }

    private:
      mutable bool cancelled_{};
  };

  /// Reports the newly applied frame mode on a subsequent event pass.
  struct WindowDecorationChangedEvent final : WindowEvent {
      WindowDecoration decoration{};
  };

  struct WindowTitleBarChangedEvent final : WindowEvent {};

  struct WindowButtonStateChangedEvent final : WindowEvent {
      WindowButton button{};
      WindowButtonState state{};
  };

  struct WindowFrameInsetsChangedEvent final : WindowEvent {};

  struct WindowThemeChangedEvent final : WindowEvent {};

  struct WindowHitTestEvent final : WindowEvent {};

  struct WindowIccProfileChangedEvent final : WindowEvent {};

  struct WindowDisplayChangedEvent final : WindowEvent {
      std::uint32_t displayId{};
  };

  struct WindowDisplayScaleChangedEvent final : WindowEvent {};

  struct WindowSafeAreaChangedEvent final : WindowEvent {};

  struct WindowOccludedEvent final : WindowEvent {};

  struct WindowEnterFullscreenEvent final : WindowEvent {};

  struct WindowLeaveFullscreenEvent final : WindowEvent {};

  /// Removal notification. The old ID may no longer resolve.
  struct WindowDestroyedEvent final : WindowEvent {};

  struct WindowHdrStateChangedEvent final : WindowEvent {};

  /// Physical scan code and layout key code. The optional code point is not committed text.
  struct KeyEvent : PlatformEvent {
      std::uint32_t keyboardId{}, keyCode{}, scanCode{};
      std::uint16_t modifiers{}, raw{};
      bool repeat{};
      // Layout key, not committed text. Non-character keys have no code point.
      std::optional<char32_t> codePoint;
  };

  struct KeyPressEvent final : KeyEvent {};

  struct KeyReleaseEvent final : KeyEvent {};

  /// Owned committed UTF-8 received while text input is active.
  struct TextInputEvent : PlatformEvent {
      std::string text;
  };

  /// In-progress composition with the native selection range.
  struct TextEditingEvent : PlatformEvent {
      std::string text;
      std::int32_t start{}, length{};
  };

  /// Owned input method candidates and native selection index.
  struct TextEditingCandidatesEvent : PlatformEvent {
      std::vector<std::string> candidates;
      std::int32_t selectedCandidate{};
      bool horizontal{};
  };

  /// Pointer ID and window-relative coordinates.
  struct MouseEvent : PlatformEvent {
      std::uint32_t mouseId{};
      float x{}, y{};
  };

  struct MouseMoveEvent : MouseEvent {
      float deltaX{}, deltaY{};
      std::uint32_t buttons{};
  };

  struct MouseButtonEvent : MouseEvent {
      std::uint8_t button{}, clicks{};
  };

  struct MouseButtonPressEvent final : MouseButtonEvent {};

  struct MouseButtonReleaseEvent final : MouseButtonEvent {};

  /// Fractional deltas in native direction. Negate both to undo a flipped direction.
  struct MouseWheelEvent : MouseEvent {
      // Fractional SDL scroll amounts, preserving the user's scroll direction.
      float deltaX{}, deltaY{};
      bool flipped{};
      std::optional<std::int32_t> ticksX, ticksY;
  };

  /// Touch and finger IDs with normalized coordinates, motion and pressure.
  struct FingerEvent : PlatformEvent {
      std::uint64_t touchId{}, fingerId{};
      float x{}, y{}, deltaX{}, deltaY{}, pressure{};
  };

  struct FingerDownEvent final : FingerEvent {};

  struct FingerUpEvent final : FingerEvent {};

  struct FingerMotionEvent final : FingerEvent {};

  struct FingerCanceledEvent final : FingerEvent {};

  /// Native pinch gesture scale, available with SDL 3.4 headers.
  struct PinchEvent : PlatformEvent {
      float scale{};
  };

  struct PinchBeginEvent final : PinchEvent {};

  struct PinchUpdateEvent final : PinchEvent {};

  struct PinchEndEvent final : PinchEvent {};

  /// Stylus ID with optional native state and device type.
  struct PenEvent : PlatformEvent {
      std::uint32_t penId{};
      std::optional<std::uint32_t> state;
      std::optional<int> deviceType;
  };

  struct PenProximityEvent : PenEvent {};

  struct PenProximityInEvent final : PenProximityEvent {};

  struct PenProximityOutEvent final : PenProximityEvent {};

  struct PenMotionEvent : PenEvent {
      float x{}, y{};
  };

  struct PenTouchEvent : PenEvent {
      float x{}, y{};
      bool eraser{};
  };

  struct PenDownEvent final : PenTouchEvent {};

  struct PenUpEvent final : PenTouchEvent {};

  struct PenButtonEvent : PenEvent {
      float x{}, y{};
      std::uint8_t button{};
  };

  struct PenButtonDownEvent final : PenButtonEvent {};

  struct PenButtonUpEvent final : PenButtonEvent {};

  struct PenAxisEvent : PenEvent {
      float x{}, y{};
      int axis{};
      float value{};
  };

  /// Drop location with copied source and payload strings.
  struct DropEvent : PlatformEvent {
      float x{}, y{};
      std::string source, data;
  };

  struct DropBeginEvent final : DropEvent {};

  struct DropFileEvent final : DropEvent {};

  struct DropTextEvent final : DropEvent {};

  struct DropPositionEvent final : DropEvent {};

  struct DropCompleteEvent final : DropEvent {};

  /// Clipboard notification retaining copies of the advertised MIME types.
  struct ClipboardUpdateEvent : PlatformEvent {
      bool owner{};
      std::vector<std::string> mimeTypes;
  };

  struct RenderEvent : PlatformEvent {};

  struct RenderTargetsResetEvent final : RenderEvent {};

  struct RenderDeviceResetEvent final : RenderEvent {};

  struct RenderDeviceLostEvent final : RenderEvent {};

  /// Native device ID. Delivery can require additional SDL subsystem initialization.
  struct DeviceEvent : PlatformEvent {
      std::uint32_t deviceId{};
  };

  struct KeyboardDeviceEvent : DeviceEvent {};

  struct KeyboardAddedEvent final : KeyboardDeviceEvent {};

  struct KeyboardRemovedEvent final : KeyboardDeviceEvent {};

  struct MouseDeviceEvent : DeviceEvent {};

  struct MouseAddedEvent final : MouseDeviceEvent {};

  struct MouseRemovedEvent final : MouseDeviceEvent {};

  struct AudioDeviceEvent : DeviceEvent {
      bool recording{};
  };

  struct AudioDeviceAddedEvent final : AudioDeviceEvent {};

  struct AudioDeviceRemovedEvent final : AudioDeviceEvent {};

  struct AudioDeviceFormatChangedEvent final : AudioDeviceEvent {};

  struct CameraDeviceEvent : DeviceEvent {};

  struct CameraDeviceAddedEvent final : CameraDeviceEvent {};

  struct CameraDeviceRemovedEvent final : CameraDeviceEvent {};

  struct CameraDeviceApprovedEvent final : CameraDeviceEvent {};

  struct CameraDeviceDeniedEvent final : CameraDeviceEvent {};

  struct JoystickDeviceEvent : DeviceEvent {};

  struct JoystickAddedEvent final : JoystickDeviceEvent {};

  struct JoystickRemovedEvent final : JoystickDeviceEvent {};

  struct JoystickUpdateCompleteEvent final : JoystickDeviceEvent {};

  struct GamepadDeviceEvent : DeviceEvent {};

  struct GamepadAddedEvent final : GamepadDeviceEvent {};

  struct GamepadRemovedEvent final : GamepadDeviceEvent {};

  struct GamepadRemappedEvent final : GamepadDeviceEvent {};

  struct GamepadUpdateCompleteEvent final : GamepadDeviceEvent {};

  struct GamepadSteamHandleUpdatedEvent final : GamepadDeviceEvent {};

  struct JoystickAxisEvent : DeviceEvent {
      std::uint8_t axis{};
      std::int16_t value{};
  };

  struct JoystickAxisMotionEvent final : JoystickAxisEvent {};

  struct JoystickButtonEvent : DeviceEvent {
      std::uint8_t button{};
  };

  struct JoystickButtonDownEvent final : JoystickButtonEvent {};

  struct JoystickButtonUpEvent final : JoystickButtonEvent {};

  struct GamepadAxisEvent : DeviceEvent {
      std::uint8_t axis{};
      std::int16_t value{};
  };

  struct GamepadAxisMotionEvent final : GamepadAxisEvent {};

  struct GamepadButtonEvent : DeviceEvent {
      std::uint8_t button{};
  };

  struct GamepadButtonDownEvent final : GamepadButtonEvent {};

  struct GamepadButtonUpEvent final : GamepadButtonEvent {};

  struct JoystickBallMotionEvent : DeviceEvent {
      std::uint8_t ball{};
      std::int16_t deltaX{}, deltaY{};
  };

  struct JoystickHatMotionEvent : DeviceEvent {
      std::uint8_t hat{}, value{};
  };

  struct JoystickBatteryUpdatedEvent : DeviceEvent {
      int state{}, percent{};
  };

  struct GamepadTouchpadEvent : DeviceEvent {
      std::int32_t touchpad{}, finger{};
      float x{}, y{}, pressure{};
  };

  struct GamepadTouchpadDownEvent final : GamepadTouchpadEvent {};

  struct GamepadTouchpadMotionEvent final : GamepadTouchpadEvent {};

  struct GamepadTouchpadUpEvent final : GamepadTouchpadEvent {};

  struct GamepadSensorUpdateEvent : DeviceEvent {
      std::int32_t sensor{};
      std::array<float, 3> data{};
      std::uint64_t sensorTimestampNs{};
  };

  struct SensorUpdateEvent : DeviceEvent {
      std::array<float, 6> data{};
      std::uint64_t sensorTimestampNs{};
  };

  /// Sender-defined code and two borrowed pointers. The sender controls their lifetimes.
  struct UserEvent final : PlatformEvent {
      std::int32_t code{};
      void* data1{};
      void* data2{};
  };

  /// Notification for an unrecognized native type.
  struct UnknownEvent final : PlatformEvent {};
}  // namespace ladybyte::platform
