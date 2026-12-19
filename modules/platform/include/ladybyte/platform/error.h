#pragma once

#include <string>

namespace ladybyte::platform {
  enum class ErrorCode {
    InitializationFailed,
    AlreadyInitialized,
    UnsupportedBackend,
  };

  struct Error {
      ErrorCode code;
      std::string message;
  };
}  // namespace ladybyte::platform
