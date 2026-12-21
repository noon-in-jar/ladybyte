#pragma once

#include <ladybyte/core/result.h>
#include <ladybyte/platform/error.h>
#include <ladybyte/platform/export.h>

#include <cstdint>
#include <vector>

/// System clipboard. Use on the main thread with an initialized platform context.
/// Each write replaces the previous offer. Reads return independent copies.
namespace ladybyte::platform::clipboard {
  using Bytes = std::vector<std::uint8_t>;

  /// Write UTF-8 without embedded NULs. Empty text clears the clipboard.
  LB_PLATFORM_API core::Result<void, Error> writeText(const std::string& text);

  /// Read UTF-8 or fail if no text is available.
  LB_PLATFORM_API core::Result<std::string, Error> readText();

  /// Offer nonempty encoded bytes under one MIME type, e.g. "image/png".
  /// Pass by move to transfer storage. No image conversion or validation occurs.
  LB_PLATFORM_API core::Result<void, Error> writeData(std::string mimeType, Bytes data);

  /// Read encoded image or custom data by MIME type. Missing or empty data fails.
  LB_PLATFORM_API core::Result<Bytes, Error> readData(const std::string& mimeType);
}  // namespace ladybyte::platform::clipboard
