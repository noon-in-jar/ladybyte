#pragma once

#include <ladybyte/core.h>
#include <ladybyte/platform/error.h>

namespace ladybyte::platform {
  class Context {
    public:
      virtual ~Context() = default;

      Context(const Context&) = delete;
      Context& operator=(const Context&) = delete;

      Context(Context&&) = delete;
      Context& operator=(Context&&) = delete;

    protected:
      Context() = default;
  };
}  // namespace ladybyte::platform
