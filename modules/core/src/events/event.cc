#include <ladybyte/core/events/event.h>
#include <ladybyte/core/events/event_listener.h>

namespace ladybyte::core {
  Event::~Event() = default;
  EventListener::~EventListener() = default;
}  // namespace ladybyte::core
