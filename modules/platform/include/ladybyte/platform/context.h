#pragma once

#include <ladybyte/core.h>
#include <ladybyte/platform/error.h>
#include <ladybyte/platform/window.h>
#include <ladybyte/platform/window_descriptor.h>
#include <ladybyte/platform/window_id.h>

namespace ladybyte::platform {
  /// Owns windows and dispatches events on the main thread.
  class Context {
    public:
      virtual ~Context() = default;

      Context(const Context&) = delete;
      Context& operator=(const Context&) = delete;

      Context(Context&&) = delete;
      Context& operator=(Context&&) = delete;

      /// @param descriptor Positive dimensions and valid role and parent options.
      /// @return Context-local lookup key or a platform error.
      [[nodiscard]]
      virtual core::Result<WindowId, Error> createWindow(const WindowDescriptor& descriptor) = 0;

      /// Destroy the window and descendants. Deferred during event delivery.
      virtual core::Result<void, Error> destroyWindow(WindowId id) = 0;

      // Poll the shared native queue on the main thread. May invalidate window pointers.
      /// Drain shared SDL events, then release windows pending closure.
      virtual void pollEvents() = 0;

      // For applications that otherwise consume the native queue themselves.
      /// Handle pending close requests without draining unrelated events.
      virtual void processWindowCloseRequests() = 0;

      /// Borrow until removal. Unknown IDs return null.
      [[nodiscard]]
      virtual Window* getWindow(WindowId id) noexcept = 0;

      /// Read-only lookup. Unknown IDs return null.
      [[nodiscard]]
      virtual const Window* getWindow(WindowId id) const noexcept = 0;

      /// Borrow the context dispatcher for targeted and broadcast events.
      [[nodiscard]] core::EventDispatcher& getEventDispatcher() noexcept {
        return dispatcher_;
      }

    protected:
      Context() = default;

    private:
      core::EventDispatcher dispatcher_;
  };
}  // namespace ladybyte::platform
