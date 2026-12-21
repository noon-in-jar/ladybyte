#pragma once
#include <ladybyte/core/result.h>
#include <ladybyte/graphics/export.h>
#include <ladybyte/graphics/image.h>

#include <filesystem>

namespace ladybyte::graphics {
  /// Decode PNG bytes synchronously without retaining the source.
  LB_GRAPHICS_API core::Result<ImageResource, std::string>
  decodePng(std::span<const std::byte> bytes, float density = 1);
  /// Read and decode a PNG file once. Returns an owned error on failure.
  LB_GRAPHICS_API core::Result<ImageResource, std::string>
  loadPng(const std::filesystem::path& path, float density = 1);
}  // namespace ladybyte::graphics
