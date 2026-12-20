#pragma once

#include <ladybyte/core/events/event.h>

namespace ladybyte::core {
  /// Receiver borrowed for the subscription lifetime.
  class LB_CORE_API EventListener {
    public:
      virtual ~EventListener();
      /// Handle a borrowed event synchronously.
      virtual void onEvent(const Event& event) = 0;
  };
}  // namespace ladybyte::core
