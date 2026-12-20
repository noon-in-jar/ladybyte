#pragma once

#include <ladybyte/platform/backend.h>
#include <ladybyte/platform/context.h>
#include <ladybyte/platform/export.h>

#include <memory>

/// Main-thread platform lifecycle, windows and input.
namespace ladybyte::platform {
  /// Owns at most one context and releases it on destruction.
  class LB_PLATFORM_API ContextManager final {
    public:
      ContextManager() = default;
      ~ContextManager() = default;

      ContextManager(const ContextManager&) = delete;
      ContextManager& operator=(const ContextManager&) = delete;

      ContextManager(ContextManager&&) = delete;
      ContextManager& operator=(ContextManager&&) = delete;

      /// @param backend Requested platform implementation.
      /// @return Success or initialization error. Reinitialization preserves the live context.
      [[nodiscard]]
      core::Result<void, Error> initialize(Backend backend = Backend::SDL3);

      /// Detach the context and invalidate borrowed handles.
      void shutdown() noexcept;

      /// True when a context is available.
      [[nodiscard]]
      bool isInitialized() const noexcept;

      /// Borrow the current context until shutdown, or null.
      [[nodiscard]]
      Context* getContext() noexcept;

      /// Borrow the current context read-only until shutdown, or null.
      [[nodiscard]]
      const Context* getContext() const noexcept;

    private:
      // An active event pump retains its participants until callbacks finish.
      std::shared_ptr<Context> context_;
  };
}  // namespace ladybyte::platform
