#pragma once
#include <ladybyte/resources.h>

namespace ladybyte::assets {
  /// Prepare packaged archives for the current host and return its absolute resource base.
  /// Android opens APK assets as seekable streams; desktop uses files beside the executable.
  std::filesystem::path applicationResourceDirectory(resources::Bundle& bundle);
}  // namespace ladybyte::assets
