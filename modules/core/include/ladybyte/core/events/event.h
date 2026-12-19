#pragma once

#include <ladybyte/core/export.h>

namespace ladybyte::core {
  class LB_CORE_API Event {
    public:
      virtual ~Event() = 0;
  };
}  // namespace ladybyte::core
