#pragma once

#include <ladybyte/platform/file.h>

namespace ladybyte::platform::files::detail {
  core::Result<std::filesystem::path, Error> nativeDirectory(
    Directory kind, std::string_view applicationId);
}
