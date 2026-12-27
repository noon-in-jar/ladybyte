#pragma once

#include <ladybyte/core/result.h>
#include <ladybyte/platform/error.h>
#include <ladybyte/platform/export.h>

#include <filesystem>
#include <string_view>

namespace ladybyte::platform {
  /// Return the writable, per-application preferences directory.
  /// The directory may be created by the operating system if it does not exist.
  /// `organization` and `application` must be nonempty and contain no NUL bytes.
  LB_PLATFORM_API core::Result<std::filesystem::path, Error> preferencesDirectory(
    std::string_view organization, std::string_view application);
}  // namespace ladybyte::platform
