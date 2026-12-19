#pragma once

#include <ladybyte/core/events/event.h>

namespace ladybyte::core {
  class LB_CORE_API EventListener {
    public:
      virtual ~EventListener();
      virtual void onEvent(const Event& event) = 0;
  };
}  // namespace ladybyte::core
