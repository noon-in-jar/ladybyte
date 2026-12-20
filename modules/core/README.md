# Core events

Core is a compiled library. Set `BUILD_SHARED_LIBS=ON` for a shared build.
Link `ladybyte::core` or `ladybyte::ladybyte` and include `<ladybyte/core.h>`.
Use an `EventDispatcher` for immediate delivery or an `EventBus` for both
immediate and queued delivery. Each instance has its own subscriptions.

```cpp
#include <ladybyte/core.h>

struct Ready final : ladybyte::core::Event {};

struct Counter final : ladybyte::core::EventListener {
  int count = 0;

  void onEvent(const ladybyte::core::Event&) override {
    ++count;
  }
};

int main() {
  ladybyte::core::EventBus bus;
  Counter counter;
  auto connection = bus.subscribe<Ready>(counter);
  int callbacks = 0;
  auto callback = bus.subscribe<Ready>([&](const Ready&) { ++callbacks; });

  bus.publish(Ready{});
  bus.post(Ready{});
  connection.disconnect();
  bus.dispatch();

  return counter.count == 1 && callbacks == 2 ? 0 : 1;
}
```

## Delivery and lifetime

- Derive events publicly from `Event`. Subscribing to a type also matches
  its derived events. Omit the type to listen to every event. Runtime type
  matching requires C++ RTTI.
- Keep the move-only `EventConnection` alive. Destroying it or calling
  `disconnect()` stops delivery. A connection can outlive its dispatcher.
  Listener objects are borrowed and must outlive their subscriptions.
  Callbacks are owned, but references captured by callbacks are borrowed.
- `publish()` borrows the event until it returns. Listeners run synchronously
  in subscription order. During delivery, disconnecting skips pending calls.
  New subscriptions start with the next publication, including a nested one.
  Avoid retaining event references after a callback returns.
- `post()` copies a concrete lvalue or moves an rvalue into the queue. To
  transfer a polymorphic event, pass a `std::unique_ptr<Event>`. Null pointers
  are ignored. Posting a value through a concrete base reference throws
  `std::invalid_argument` if copying it would discard derived data.
- `dispatch()` delivers the events queued at entry in FIFO order to the
  listeners connected at delivery time. Posts during dispatch wait for the
  next batch. Recursive calls to `dispatch()` return immediately.
- Listener exceptions propagate and stop the current publication. During
  queued delivery the current event is consumed, and remaining events stay
  queued. Destroying a bus discards pending events.
- Use each dispatcher, its connections and its queue on one thread. Keep the
  dispatcher alive until delivery returns. No platform event loop is required.

## Geometry

Include `<ladybyte/core/geometry.h>` for `core::Rect<T>`, `core::Size<T>`,
`core::Insets<T>` and the transforms below. UI layout and canvas commands
use `float`. Graphics surfaces use `int` for pixel coordinates and dimensions.

`Size<T>` compares both dimensions exactly. `Rect<T>::empty()` returns true
unless both dimensions are positive.

`Rect<T>::contains` includes the top and left edges and excludes the bottom
and right edges. Use a matching vector from `<ladybyte/core/math/types.h>`,
such as `math::Vec2` for `float` or `math::IVec2` for `int`.

### Transforms

`core::Transform2D` and `core::Transform3D` are the float aliases of
`core::Transform2DT<T>` and `core::Transform3DT<T>`. Both default to identity.
Set `rotation` in radians for 2D and supply a unit quaternion for 3D.

`matrix()` applies local scale, then rotation, then translation to column
vectors. `transform_point()` includes the translation and `transform_vector()`
ignores it. `inverse_matrix()` throws `std::domain_error` if any scale
component is zero. Negative scale is allowed.
