#include <ladybyte/platform/events.h>

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_version.h>

#include <concepts>
#include <utility>

#include "context.h"

namespace ladybyte::platform::sdl3 {
  namespace {
    std::string copyString(const char* value) {
      return value ? value : "";
    }

    std::vector<std::string> copyStrings(const char* const* values, int count) {
      std::vector<std::string> result;
      for (int i = 0; values && i < count; ++i) {
        result.push_back(copyString(values[i]));
      }
      return result;
    }

    template <typename T>
    T makeDisplay(const SDL_DisplayEvent& source) {
      T event;
      event.displayId = source.displayID;
      event.data1 = source.data1;
      event.data2 = source.data2;
      if constexpr (std::same_as<T, DisplayOrientationEvent>) {
        event.orientation = event.data1;
      }
      return event;
    }

    template <typename T>
    T makeWindow(const SDL_WindowEvent& source) {
      T event;
      event.windowId = WindowId{source.windowID};
      event.data1 = source.data1;
      event.data2 = source.data2;
      if constexpr (std::same_as<T, WindowResizedEvent>
        || std::same_as<T, WindowPixelSizeChangedEvent>) {
        event.width = event.data1;
        event.height = event.data2;
      } else if constexpr (std::same_as<T, WindowMovedEvent>) {
        event.x = event.data1;
        event.y = event.data2;
      } else if constexpr (std::same_as<T, WindowDisplayChangedEvent>) {
        event.displayId = static_cast<std::uint32_t>(event.data1);
      } else if constexpr (std::same_as<T, WindowExposedEvent>) {
        event.liveResize = event.data1 != 0;
      }
      return event;
    }

    template <typename T>
    T makeKey(const SDL_KeyboardEvent& source) {
      T event;
      event.windowId = WindowId{source.windowID};
      event.keyboardId = source.which;
      event.keyCode = source.key;
      event.scanCode = source.scancode;
      event.modifiers = source.mod;
      event.raw = source.raw;
      event.repeat = source.repeat;
      if (source.key != 0 && source.key <= 0x10ffff
        && !(source.key >= 0xd800 && source.key <= 0xdfff)) {
        event.codePoint = static_cast<char32_t>(source.key);
      }
      return event;
    }

    TextInputEvent makeTextInput(const SDL_TextInputEvent& source) {
      TextInputEvent event;
      event.windowId = WindowId{source.windowID};
      event.text = copyString(source.text);
      return event;
    }

    TextEditingEvent makeTextEditing(const SDL_TextEditingEvent& source) {
      TextEditingEvent event;
      event.windowId = WindowId{source.windowID};
      event.text = copyString(source.text);
      event.start = source.start;
      event.length = source.length;
      return event;
    }

    TextEditingCandidatesEvent makeTextEditingCandidates(
      const SDL_TextEditingCandidatesEvent& source) {
      TextEditingCandidatesEvent event;
      event.windowId = WindowId{source.windowID};
      event.candidates = copyStrings(source.candidates, source.num_candidates);
      event.selectedCandidate = source.selected_candidate;
      event.horizontal = source.horizontal;
      return event;
    }

    MouseMoveEvent makeMouseMove(const SDL_MouseMotionEvent& source) {
      MouseMoveEvent event;
      event.windowId = WindowId{source.windowID};
      event.mouseId = source.which;
      event.x = source.x;
      event.y = source.y;
      event.deltaX = source.xrel;
      event.deltaY = source.yrel;
      event.buttons = source.state;
      return event;
    }

    template <typename T>
    T makeMouseButton(const SDL_MouseButtonEvent& source) {
      T event;
      event.windowId = WindowId{source.windowID};
      event.mouseId = source.which;
      event.x = source.x;
      event.y = source.y;
      event.button = source.button;
      event.clicks = source.clicks;
      return event;
    }

    MouseWheelEvent makeMouseWheel(const SDL_MouseWheelEvent& source) {
      MouseWheelEvent event;
      event.windowId = WindowId{source.windowID};
      event.mouseId = source.which;
      event.x = source.mouse_x;
      event.y = source.mouse_y;
      event.deltaX = source.x;
      event.deltaY = source.y;
      event.flipped = source.direction == SDL_MOUSEWHEEL_FLIPPED;
#if SDL_VERSION_ATLEAST(3, 2, 12)
      if (SDL_GetVersion() >= SDL_VERSIONNUM(3, 2, 12)) {
        event.ticksX = source.integer_x;
        event.ticksY = source.integer_y;
      }
#endif
      return event;
    }

    template <typename T>
    T makeFinger(const SDL_TouchFingerEvent& source) {
      T event;
      event.windowId = WindowId{source.windowID};
      event.touchId = source.touchID;
      event.fingerId = source.fingerID;
      event.x = source.x;
      event.y = source.y;
      event.deltaX = source.dx;
      event.deltaY = source.dy;
      event.pressure = source.pressure;
      return event;
    }

#if SDL_VERSION_ATLEAST(3, 4, 0)
    template <typename T>
    T makePinch(const SDL_PinchFingerEvent& source) {
      T event;
      event.windowId = WindowId{source.windowID};
      event.scale = source.scale;
      return event;
    }

#endif
    template <typename T>
    T makePenProximity(const SDL_PenProximityEvent& source) {
      T event;
      event.windowId = WindowId{source.windowID};
      event.penId = source.which;
#if SDL_VERSION_ATLEAST(3, 4, 16)
      if (SDL_GetVersion() >= SDL_VERSIONNUM(3, 4, 16)) {
        event.state = source.pen_state;
      }
#endif

#if SDL_VERSION_ATLEAST(3, 4, 18)
      if (SDL_GetVersion() >= SDL_VERSIONNUM(3, 4, 18)) {
        event.deviceType = source.device_type;
      }
#endif
      return event;
    }

    PenMotionEvent makePenMotion(const SDL_PenMotionEvent& source) {
      PenMotionEvent event;
      event.windowId = WindowId{source.windowID};
      event.penId = source.which;
      event.x = source.x;
      event.y = source.y;
      event.state = source.pen_state;
#if SDL_VERSION_ATLEAST(3, 4, 18)
      if (SDL_GetVersion() >= SDL_VERSIONNUM(3, 4, 18)) {
        event.deviceType = source.device_type;
      }
#endif
      return event;
    }

    template <typename T>
    T makePenTouch(const SDL_PenTouchEvent& source) {
      T event;
      event.windowId = WindowId{source.windowID};
      event.penId = source.which;
      event.eraser = source.eraser;
      event.x = source.x;
      event.y = source.y;
      event.state = source.pen_state;
#if SDL_VERSION_ATLEAST(3, 4, 18)
      if (SDL_GetVersion() >= SDL_VERSIONNUM(3, 4, 18)) {
        event.deviceType = source.device_type;
      }
#endif
      return event;
    }

    template <typename T>
    T makePenButton(const SDL_PenButtonEvent& source) {
      T event;
      event.windowId = WindowId{source.windowID};
      event.penId = source.which;
      event.button = source.button;
      event.x = source.x;
      event.y = source.y;
      event.state = source.pen_state;
#if SDL_VERSION_ATLEAST(3, 4, 18)
      if (SDL_GetVersion() >= SDL_VERSIONNUM(3, 4, 18)) {
        event.deviceType = source.device_type;
      }
#endif
      return event;
    }

    PenAxisEvent makePenAxis(const SDL_PenAxisEvent& source) {
      PenAxisEvent event;
      event.windowId = WindowId{source.windowID};
      event.penId = source.which;
      event.axis = source.axis;
      event.value = source.value;
      event.x = source.x;
      event.y = source.y;
      event.state = source.pen_state;
#if SDL_VERSION_ATLEAST(3, 4, 18)
      if (SDL_GetVersion() >= SDL_VERSIONNUM(3, 4, 18)) {
        event.deviceType = source.device_type;
      }
#endif
      return event;
    }

    template <typename T>
    T makeDrop(const SDL_DropEvent& source) {
      T event;
      event.windowId = WindowId{source.windowID};
      event.x = source.x;
      event.y = source.y;
      event.source = copyString(source.source);
      event.data = copyString(source.data);
      return event;
    }

    ClipboardUpdateEvent makeClipboardUpdate(const SDL_ClipboardEvent& source) {
      ClipboardUpdateEvent event;
      event.owner = source.owner;
      event.mimeTypes = copyStrings(source.mime_types, source.num_mime_types);
      return event;
    }

    template <typename T>
    T makeRender(const SDL_RenderEvent& source) {
      T event;
      event.windowId = WindowId{source.windowID};
      return event;
    }

    template <typename T>
    T makeDevice(std::uint32_t id) {
      T event;
      event.deviceId = id;
      return event;
    }

    template <typename T>
    T makeAudioDevice(const SDL_AudioDeviceEvent& source) {
      T event;
      event.deviceId = source.which;
      event.recording = source.recording;
      return event;
    }

    JoystickAxisMotionEvent makeJoystickAxis(const SDL_JoyAxisEvent& source) {
      JoystickAxisMotionEvent event;
      event.deviceId = source.which;
      event.axis = source.axis;
      event.value = source.value;
      return event;
    }

    template <typename T>
    T makeJoystickButton(const SDL_JoyButtonEvent& source) {
      T event;
      event.deviceId = source.which;
      event.button = source.button;
      return event;
    }

    GamepadAxisMotionEvent makeGamepadAxis(const SDL_GamepadAxisEvent& source) {
      GamepadAxisMotionEvent event;
      event.deviceId = source.which;
      event.axis = source.axis;
      event.value = source.value;
      return event;
    }

    template <typename T>
    T makeGamepadButton(const SDL_GamepadButtonEvent& source) {
      T event;
      event.deviceId = source.which;
      event.button = source.button;
      return event;
    }

    JoystickBallMotionEvent makeJoystickBallMotion(const SDL_JoyBallEvent& source) {
      JoystickBallMotionEvent event;
      event.deviceId = source.which;
      event.ball = source.ball;
      event.deltaX = source.xrel;
      event.deltaY = source.yrel;
      return event;
    }

    JoystickHatMotionEvent makeJoystickHatMotion(const SDL_JoyHatEvent& source) {
      JoystickHatMotionEvent event;
      event.deviceId = source.which;
      event.hat = source.hat;
      event.value = source.value;
      return event;
    }

    JoystickBatteryUpdatedEvent makeJoystickBatteryUpdated(const SDL_JoyBatteryEvent& source) {
      JoystickBatteryUpdatedEvent event;
      event.deviceId = source.which;
      event.state = source.state;
      event.percent = source.percent;
      return event;
    }

    template <typename T>
    T makeGamepadTouchpad(const SDL_GamepadTouchpadEvent& source) {
      T event;
      event.deviceId = source.which;
      event.touchpad = source.touchpad;
      event.finger = source.finger;
      event.x = source.x;
      event.y = source.y;
      event.pressure = source.pressure;
      return event;
    }

    GamepadSensorUpdateEvent makeGamepadSensorUpdate(const SDL_GamepadSensorEvent& source) {
      GamepadSensorUpdateEvent event;
      event.deviceId = source.which;
      event.sensor = source.sensor;
      event.data = std::to_array(source.data);
      event.sensorTimestampNs = source.sensor_timestamp;
      return event;
    }

    SensorUpdateEvent makeSensorUpdate(const SDL_SensorEvent& source) {
      SensorUpdateEvent event;
      event.deviceId = source.which;
      event.data = std::to_array(source.data);
      event.sensorTimestampNs = source.sensor_timestamp;
      return event;
    }

  }  // namespace

  void Context::translateEvent(const SDL_Event& source, const Participants& active) {
    auto send = [&](PlatformEvent&& event) {
      event.timestampNs = source.common.timestamp;
      event.nativeType = source.type;
      routeEvent(event, active);
    };
    switch (source.type) {
      case SDL_EVENT_QUIT:
        return send(QuitEvent{});
      case SDL_EVENT_TERMINATING:
        return send(TerminatingEvent{});
      case SDL_EVENT_LOW_MEMORY:
        return send(LowMemoryEvent{});
      case SDL_EVENT_WILL_ENTER_BACKGROUND:
        return send(WillEnterBackgroundEvent{});
      case SDL_EVENT_DID_ENTER_BACKGROUND:
        return send(DidEnterBackgroundEvent{});
      case SDL_EVENT_WILL_ENTER_FOREGROUND:
        return send(WillEnterForegroundEvent{});
      case SDL_EVENT_DID_ENTER_FOREGROUND:
        return send(DidEnterForegroundEvent{});
      case SDL_EVENT_LOCALE_CHANGED:
        return send(LocaleChangedEvent{});
      case SDL_EVENT_SYSTEM_THEME_CHANGED:
        return send(SystemThemeChangedEvent{});
      case SDL_EVENT_KEYMAP_CHANGED:
        return send(KeymapChangedEvent{});
#if SDL_VERSION_ATLEAST(3, 4, 0)
      case SDL_EVENT_SCREEN_KEYBOARD_SHOWN:
        return send(ScreenKeyboardShownEvent{});
      case SDL_EVENT_SCREEN_KEYBOARD_HIDDEN:
        return send(ScreenKeyboardHiddenEvent{});
#endif
      case SDL_EVENT_DISPLAY_ORIENTATION:
        return send(makeDisplay<DisplayOrientationEvent>(source.display));
      case SDL_EVENT_DISPLAY_ADDED:
        return send(makeDisplay<DisplayAddedEvent>(source.display));
      case SDL_EVENT_DISPLAY_REMOVED:
        return send(makeDisplay<DisplayRemovedEvent>(source.display));
      case SDL_EVENT_DISPLAY_MOVED:
        return send(makeDisplay<DisplayMovedEvent>(source.display));
      case SDL_EVENT_DISPLAY_DESKTOP_MODE_CHANGED:
        return send(makeDisplay<DisplayDesktopModeChangedEvent>(source.display));
      case SDL_EVENT_DISPLAY_CURRENT_MODE_CHANGED:
        return send(makeDisplay<DisplayCurrentModeChangedEvent>(source.display));
      case SDL_EVENT_DISPLAY_CONTENT_SCALE_CHANGED:
        return send(makeDisplay<DisplayContentScaleChangedEvent>(source.display));
#if SDL_VERSION_ATLEAST(3, 4, 0)
      case SDL_EVENT_DISPLAY_USABLE_BOUNDS_CHANGED:
        return send(makeDisplay<DisplayUsableBoundsChangedEvent>(source.display));
#endif
      case SDL_EVENT_WINDOW_SHOWN:
        return send(makeWindow<WindowShownEvent>(source.window));
      case SDL_EVENT_WINDOW_HIDDEN:
        return send(makeWindow<WindowHiddenEvent>(source.window));
      case SDL_EVENT_WINDOW_EXPOSED:
        return send(makeWindow<WindowExposedEvent>(source.window));
      case SDL_EVENT_WINDOW_MOVED:
        return send(makeWindow<WindowMovedEvent>(source.window));
      case SDL_EVENT_WINDOW_RESIZED:
        return send(makeWindow<WindowResizedEvent>(source.window));
      case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        return send(makeWindow<WindowPixelSizeChangedEvent>(source.window));
      case SDL_EVENT_WINDOW_METAL_VIEW_RESIZED:
        return send(makeWindow<WindowMetalViewResizedEvent>(source.window));
      case SDL_EVENT_WINDOW_MINIMIZED:
        return send(makeWindow<WindowMinimizedEvent>(source.window));
      case SDL_EVENT_WINDOW_MAXIMIZED:
        return send(makeWindow<WindowMaximizedEvent>(source.window));
      case SDL_EVENT_WINDOW_RESTORED:
        return send(makeWindow<WindowRestoredEvent>(source.window));
      case SDL_EVENT_WINDOW_MOUSE_ENTER:
        return send(makeWindow<WindowMouseEnterEvent>(source.window));
      case SDL_EVENT_WINDOW_MOUSE_LEAVE:
        return send(makeWindow<WindowMouseLeaveEvent>(source.window));
      case SDL_EVENT_WINDOW_FOCUS_GAINED:
        return send(makeWindow<WindowFocusGainedEvent>(source.window));
      case SDL_EVENT_WINDOW_FOCUS_LOST:
        return send(makeWindow<WindowFocusLostEvent>(source.window));
      case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        return send(makeWindow<WindowCloseRequestedEvent>(source.window));
      case SDL_EVENT_WINDOW_HIT_TEST:
        return send(makeWindow<WindowHitTestEvent>(source.window));
      case SDL_EVENT_WINDOW_ICCPROF_CHANGED:
        return send(makeWindow<WindowIccProfileChangedEvent>(source.window));
      case SDL_EVENT_WINDOW_DISPLAY_CHANGED:
        return send(makeWindow<WindowDisplayChangedEvent>(source.window));
      case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
        return send(makeWindow<WindowDisplayScaleChangedEvent>(source.window));
      case SDL_EVENT_WINDOW_SAFE_AREA_CHANGED:
        return send(makeWindow<WindowSafeAreaChangedEvent>(source.window));
      case SDL_EVENT_WINDOW_OCCLUDED:
        return send(makeWindow<WindowOccludedEvent>(source.window));
      case SDL_EVENT_WINDOW_ENTER_FULLSCREEN:
        return send(makeWindow<WindowEnterFullscreenEvent>(source.window));
      case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN:
        return send(makeWindow<WindowLeaveFullscreenEvent>(source.window));
      case SDL_EVENT_WINDOW_DESTROYED:
        return send(makeWindow<WindowDestroyedEvent>(source.window));
      case SDL_EVENT_WINDOW_HDR_STATE_CHANGED:
        return send(makeWindow<WindowHdrStateChangedEvent>(source.window));
      case SDL_EVENT_KEY_DOWN:
        return send(makeKey<KeyPressEvent>(source.key));
      case SDL_EVENT_KEY_UP:
        return send(makeKey<KeyReleaseEvent>(source.key));
      case SDL_EVENT_TEXT_INPUT:
        return send(makeTextInput(source.text));
      case SDL_EVENT_TEXT_EDITING:
        return send(makeTextEditing(source.edit));
      case SDL_EVENT_TEXT_EDITING_CANDIDATES:
        return send(makeTextEditingCandidates(source.edit_candidates));
      case SDL_EVENT_MOUSE_MOTION:
        return send(makeMouseMove(source.motion));
      case SDL_EVENT_MOUSE_BUTTON_DOWN:
        return send(makeMouseButton<MouseButtonPressEvent>(source.button));
      case SDL_EVENT_MOUSE_BUTTON_UP:
        return send(makeMouseButton<MouseButtonReleaseEvent>(source.button));
      case SDL_EVENT_MOUSE_WHEEL:
        return send(makeMouseWheel(source.wheel));
      case SDL_EVENT_FINGER_DOWN:
        return send(makeFinger<FingerDownEvent>(source.tfinger));
      case SDL_EVENT_FINGER_UP:
        return send(makeFinger<FingerUpEvent>(source.tfinger));
      case SDL_EVENT_FINGER_MOTION:
        return send(makeFinger<FingerMotionEvent>(source.tfinger));
      case SDL_EVENT_FINGER_CANCELED:
        return send(makeFinger<FingerCanceledEvent>(source.tfinger));
#if SDL_VERSION_ATLEAST(3, 4, 0)
      case SDL_EVENT_PINCH_BEGIN:
        return send(makePinch<PinchBeginEvent>(source.pinch));
      case SDL_EVENT_PINCH_UPDATE:
        return send(makePinch<PinchUpdateEvent>(source.pinch));
      case SDL_EVENT_PINCH_END:
        return send(makePinch<PinchEndEvent>(source.pinch));
#endif
      case SDL_EVENT_PEN_PROXIMITY_IN:
        return send(makePenProximity<PenProximityInEvent>(source.pproximity));
      case SDL_EVENT_PEN_PROXIMITY_OUT:
        return send(makePenProximity<PenProximityOutEvent>(source.pproximity));
      case SDL_EVENT_PEN_MOTION:
        return send(makePenMotion(source.pmotion));
      case SDL_EVENT_PEN_DOWN:
        return send(makePenTouch<PenDownEvent>(source.ptouch));
      case SDL_EVENT_PEN_UP:
        return send(makePenTouch<PenUpEvent>(source.ptouch));
      case SDL_EVENT_PEN_BUTTON_DOWN:
        return send(makePenButton<PenButtonDownEvent>(source.pbutton));
      case SDL_EVENT_PEN_BUTTON_UP:
        return send(makePenButton<PenButtonUpEvent>(source.pbutton));
      case SDL_EVENT_PEN_AXIS:
        return send(makePenAxis(source.paxis));
      case SDL_EVENT_DROP_BEGIN:
        return send(makeDrop<DropBeginEvent>(source.drop));
      case SDL_EVENT_DROP_FILE:
        return send(makeDrop<DropFileEvent>(source.drop));
      case SDL_EVENT_DROP_TEXT:
        return send(makeDrop<DropTextEvent>(source.drop));
      case SDL_EVENT_DROP_POSITION:
        return send(makeDrop<DropPositionEvent>(source.drop));
      case SDL_EVENT_DROP_COMPLETE:
        return send(makeDrop<DropCompleteEvent>(source.drop));
      case SDL_EVENT_CLIPBOARD_UPDATE:
        return send(makeClipboardUpdate(source.clipboard));
      case SDL_EVENT_RENDER_TARGETS_RESET:
        return send(makeRender<RenderTargetsResetEvent>(source.render));
      case SDL_EVENT_RENDER_DEVICE_RESET:
        return send(makeRender<RenderDeviceResetEvent>(source.render));
      case SDL_EVENT_RENDER_DEVICE_LOST:
        return send(makeRender<RenderDeviceLostEvent>(source.render));
      case SDL_EVENT_KEYBOARD_ADDED:
        return send(makeDevice<KeyboardAddedEvent>(source.kdevice.which));
      case SDL_EVENT_KEYBOARD_REMOVED:
        return send(makeDevice<KeyboardRemovedEvent>(source.kdevice.which));
      case SDL_EVENT_MOUSE_ADDED:
        return send(makeDevice<MouseAddedEvent>(source.mdevice.which));
      case SDL_EVENT_MOUSE_REMOVED:
        return send(makeDevice<MouseRemovedEvent>(source.mdevice.which));
      case SDL_EVENT_AUDIO_DEVICE_ADDED:
        return send(makeAudioDevice<AudioDeviceAddedEvent>(source.adevice));
      case SDL_EVENT_AUDIO_DEVICE_REMOVED:
        return send(makeAudioDevice<AudioDeviceRemovedEvent>(source.adevice));
      case SDL_EVENT_AUDIO_DEVICE_FORMAT_CHANGED:
        return send(makeAudioDevice<AudioDeviceFormatChangedEvent>(source.adevice));
      case SDL_EVENT_CAMERA_DEVICE_ADDED:
        return send(makeDevice<CameraDeviceAddedEvent>(source.cdevice.which));
      case SDL_EVENT_CAMERA_DEVICE_REMOVED:
        return send(makeDevice<CameraDeviceRemovedEvent>(source.cdevice.which));
      case SDL_EVENT_CAMERA_DEVICE_APPROVED:
        return send(makeDevice<CameraDeviceApprovedEvent>(source.cdevice.which));
      case SDL_EVENT_CAMERA_DEVICE_DENIED:
        return send(makeDevice<CameraDeviceDeniedEvent>(source.cdevice.which));
      case SDL_EVENT_JOYSTICK_ADDED:
        return send(makeDevice<JoystickAddedEvent>(source.jdevice.which));
      case SDL_EVENT_JOYSTICK_REMOVED:
        return send(makeDevice<JoystickRemovedEvent>(source.jdevice.which));
      case SDL_EVENT_JOYSTICK_UPDATE_COMPLETE:
        return send(makeDevice<JoystickUpdateCompleteEvent>(source.jdevice.which));
      case SDL_EVENT_GAMEPAD_ADDED:
        return send(makeDevice<GamepadAddedEvent>(source.gdevice.which));
      case SDL_EVENT_GAMEPAD_REMOVED:
        return send(makeDevice<GamepadRemovedEvent>(source.gdevice.which));
      case SDL_EVENT_GAMEPAD_REMAPPED:
        return send(makeDevice<GamepadRemappedEvent>(source.gdevice.which));
      case SDL_EVENT_GAMEPAD_UPDATE_COMPLETE:
        return send(makeDevice<GamepadUpdateCompleteEvent>(source.gdevice.which));
      case SDL_EVENT_GAMEPAD_STEAM_HANDLE_UPDATED:
        return send(makeDevice<GamepadSteamHandleUpdatedEvent>(source.gdevice.which));
      case SDL_EVENT_JOYSTICK_AXIS_MOTION:
        return send(makeJoystickAxis(source.jaxis));
      case SDL_EVENT_JOYSTICK_BUTTON_DOWN:
        return send(makeJoystickButton<JoystickButtonDownEvent>(source.jbutton));
      case SDL_EVENT_JOYSTICK_BUTTON_UP:
        return send(makeJoystickButton<JoystickButtonUpEvent>(source.jbutton));
      case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        return send(makeGamepadAxis(source.gaxis));
      case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        return send(makeGamepadButton<GamepadButtonDownEvent>(source.gbutton));
      case SDL_EVENT_GAMEPAD_BUTTON_UP:
        return send(makeGamepadButton<GamepadButtonUpEvent>(source.gbutton));
      case SDL_EVENT_JOYSTICK_BALL_MOTION:
        return send(makeJoystickBallMotion(source.jball));
      case SDL_EVENT_JOYSTICK_HAT_MOTION:
        return send(makeJoystickHatMotion(source.jhat));
      case SDL_EVENT_JOYSTICK_BATTERY_UPDATED:
        return send(makeJoystickBatteryUpdated(source.jbattery));
      case SDL_EVENT_GAMEPAD_TOUCHPAD_DOWN:
        return send(makeGamepadTouchpad<GamepadTouchpadDownEvent>(source.gtouchpad));
      case SDL_EVENT_GAMEPAD_TOUCHPAD_MOTION:
        return send(makeGamepadTouchpad<GamepadTouchpadMotionEvent>(source.gtouchpad));
      case SDL_EVENT_GAMEPAD_TOUCHPAD_UP:
        return send(makeGamepadTouchpad<GamepadTouchpadUpEvent>(source.gtouchpad));
      case SDL_EVENT_GAMEPAD_SENSOR_UPDATE:
        return send(makeGamepadSensorUpdate(source.gsensor));
      case SDL_EVENT_SENSOR_UPDATE:
        return send(makeSensorUpdate(source.sensor));
      default:
        if (source.type >= SDL_EVENT_USER && source.type < SDL_EVENT_LAST) {
          UserEvent event;
          event.windowId = WindowId{source.user.windowID};
          event.code = source.user.code;
          event.data1 = source.user.data1;
          event.data2 = source.user.data2;
          return send(std::move(event));
        }
        return send(UnknownEvent{});
    }
  }
}  // namespace ladybyte::platform::sdl3
