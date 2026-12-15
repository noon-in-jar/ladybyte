# Gamepad

```{module-badge} platform
```

```{container} api-symbol-header
Platform · `ladybyte::platform` · link `ladybyte::platform`
```

For dispatch timing, metadata and usage, see the [gamepad guide](../../guide/gamepad.md) and the [backend matrix](../../compatibility.md).

During an Application frame, matching listeners receive events after state synchronization. Payloads can be published synthetically with window and device metadata. Only the motion and resize cases identified below can coalesce. Default prevention applies to supported close requests.

## `Axis`

Header `<ladybyte/platform/events.h>`.

```{doxygenenum} ladybyte::platform::Axis
```

## `GamepadAxisChanged`

Header `<ladybyte/platform/events.h>`.

Publish from a client poller. The snapshot clamps by axis class; callbacks receive the original reading.

```{doxygenstruct} ladybyte::platform::GamepadAxisChanged
:members:
```

## `GamepadButtonPressed`

Header `<ladybyte/platform/events.h>`.

Publish from a client poller. Adds the controller button to the held and pressed sets.

```{doxygenstruct} ladybyte::platform::GamepadButtonPressed
:members:
```

## `GamepadButtonReleased`

Header `<ladybyte/platform/events.h>`.

Publish from a client poller or observe synthetic recovery. Removes the button from the held set.

```{doxygenstruct} ladybyte::platform::GamepadButtonReleased
:members:
```

## `GamepadConnected`

Header `<ladybyte/platform/events.h>`.

Publish from a client poller. Marks the target device connected.

```{doxygenstruct} ladybyte::platform::GamepadConnected
:members:
```

## `GamepadDisconnected`

Header `<ladybyte/platform/events.h>`.

Publish from a client poller. Clears axes and releases held controls for matching device identities.

```{doxygenstruct} ladybyte::platform::GamepadDisconnected
:members:
```

## Publish an externally sampled axis

A client with its own poller can publish an axis reading to a managed window. Capture the shared queue before starting the poller.

```cpp
using namespace ladybyte::platform;
auto queue = app.publisher();
const DeviceId controller = 7;
const auto result = queue->publish(
    {GamepadAxisChanged{Axis::LeftX, 0.25f}, id, controller, true});
```
