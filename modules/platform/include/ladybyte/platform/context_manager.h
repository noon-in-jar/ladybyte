#pragma once

#include <ladybyte/platform/backend.h>
#include <ladybyte/platform/context.h>
#include <ladybyte/platform/export.h>

#include <memory>

namespace ladybyte::platform {
  class LB_PLATFORM_API ContextManager final {
    public:
      ContextManager() = default;
      ~ContextManager() = default;

      ContextManager(const ContextManager&) = delete;
      ContextManager& operator=(const ContextManager&) = delete;

      ContextManager(ContextManager&&) = delete;
      ContextManager& operator=(ContextManager&&) = delete;

      [[nodiscard]]
      core::Result<void, Error> initialize(Backend backend = Backend::SDL3);

      void shutdown() noexcept;

      [[nodiscard]]
      bool isInitialized() const noexcept;

      [[nodiscard]]
      Context* getContext() noexcept;

      [[nodiscard]]
      const Context* getContext() const noexcept;

    private:
      // An active event pump retains its participants until callbacks finish.
      std::shared_ptr<Context> context_;
  };
}  // namespace ladybyte::platform
