#include <ladybyte/platform/context_manager.h>

#include <expected>
#include <utility>

#include "backends/sdl3/context.h"

namespace ladybyte::platform {
  core::Result<void, Error> ContextManager::initialize(Backend backend) {
    if (context_) {
      return std::unexpected(Error{.code = ErrorCode::AlreadyInitialized,
        .message = "Platform context is already initialized."});
    }

    switch (backend) {
      case Backend::SDL3:
        {
          auto result = sdl3::Context::create();

          if (!result) {
            return std::unexpected(std::move(result.error()));
          }

          context_ = std::move(result.value());

          return {};
        }
    }

    return std::unexpected(
      Error{.code = ErrorCode::UnsupportedBackend, .message = "Unsupported platform backend."});
  }

  void ContextManager::shutdown() noexcept {
    context_.reset();
  }

  bool ContextManager::isInitialized() const noexcept {
    return context_ != nullptr;
  }

  Context* ContextManager::getContext() noexcept {
    return context_.get();
  }

  const Context* ContextManager::getContext() const noexcept {
    return context_.get();
  }
}  // namespace ladybyte::platform
