#pragma once

#include <ladybyte/core/export.h>

namespace ladybyte::core {
  /// Polymorphic base for synchronous and queued notifications.
  class LB_CORE_API Event {
    public:
      virtual ~Event() = 0;
  };
}  // namespace ladybyte::core
