#pragma once

#include <ladybyte/core.h>
#include <ladybyte/platform/error.h>
#include <ladybyte/platform/window.h>
#include <ladybyte/platform/window_descriptor.h>
#include <ladybyte/platform/window_id.h>

namespace ladybyte::platform {
  class Context {
    public:
      virtual ~Context() = default;

      Context(const Context&) = delete;
      Context& operator=(const Context&) = delete;

      Context(Context&&) = delete;
      Context& operator=(Context&&) = delete;

      [[nodiscard]]
      virtual core::Result<WindowId, Error> createWindow(const WindowDescriptor& descriptor) = 0;

      virtual core::Result<void, Error> destroyWindow(WindowId id) = 0;

      // Call on the main thread before polling other events. May invalidate window pointers.
      virtual void processWindowCloseRequests() = 0;

      [[nodiscard]]
      virtual Window* getWindow(WindowId id) noexcept = 0;

      [[nodiscard]]
      virtual const Window* getWindow(WindowId id) const noexcept = 0;

    protected:
      Context() = default;
  };
}  // namespace ladybyte::platform
