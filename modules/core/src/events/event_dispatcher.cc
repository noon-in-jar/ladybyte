#include <ladybyte/core/events/event_dispatcher.h>

#include <algorithm>
#include <utility>

#include "event_connection_state.h"

namespace ladybyte::core {
  EventDispatcher::~EventDispatcher() = default;

  EventConnection EventDispatcher::addListener(std::function<void(const Event&)> callback) {
    removeDisconnected();
    auto state = std::make_shared<EventConnection::State>();
    state->callback = std::make_shared<std::function<void(const Event&)>>(std::move(callback));
    listeners_.push_back(state);
    return EventConnection(state);
  }

  void EventDispatcher::publishEvent(const Event& event) {
    removeDisconnected();
    // Keep this delivery stable if listeners subscribe or publish recursively.
    const auto snapshot = listeners_;
    for (const auto& state : snapshot) {
      // A listener can disconnect itself without destroying its active callback.
      if (auto callback = state->callback) {
        (*callback)(event);
      }
    }
  }

  void EventDispatcher::removeDisconnected() {
    std::erase_if(listeners_, [](const auto& state) {
      return !state->callback;
    });
  }
}  // namespace ladybyte::core
