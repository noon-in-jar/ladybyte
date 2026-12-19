#pragma once

#include <ladybyte/core/events/event.h>
#include <ladybyte/core/events/event_connection.h>

#include <functional>
#include <memory>

namespace ladybyte::core {
  struct EventConnection::State {
      std::shared_ptr<std::function<void(const Event&)>> callback;
  };
}  // namespace ladybyte::core
