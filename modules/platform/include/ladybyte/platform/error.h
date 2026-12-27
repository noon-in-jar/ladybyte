#pragma once

#include <string>

namespace ladybyte::platform {
  enum class ErrorCode {
    InitializationFailed,
    AlreadyInitialized,
    UnsupportedBackend,
    InvalidWindowDescriptor,
    WindowNotFound,
    WindowCreationFailed,
    WindowOperationFailed,
    UnsupportedOperation,
    ClipboardOperationFailed,
    FileLocationFailed,
  };

  struct Error {
      ErrorCode code;
      std::string message;
  };
}  // namespace ladybyte::platform
