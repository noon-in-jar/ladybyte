#include <ladybyte/core/events/event_connection.h>

#include <utility>

#include "event_connection_state.h"

namespace ladybyte::core {
  EventConnection::~EventConnection() {
    disconnect();
  }

  EventConnection::EventConnection(EventConnection&& other) noexcept
    : state_(std::move(other.state_)) {
  }

  EventConnection& EventConnection::operator=(EventConnection&& other) noexcept {
    if (this != &other) {
      disconnect();
      state_ = std::move(other.state_);
    }

    return *this;
  }

  void EventConnection::disconnect() noexcept {
    if (auto state = state_.lock()) {
      state->callback.reset();
    }

    state_.reset();
  }

  bool EventConnection::isConnected() const noexcept {
    const auto state = state_.lock();
    return state && state->callback;
  }

  EventConnection::EventConnection(const std::shared_ptr<State>& state) noexcept
    : state_(state) {
  }
}  // namespace ladybyte::core
