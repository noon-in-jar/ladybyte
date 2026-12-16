/// @file
#pragma once

#include <ladybyte/image/decode_options.h>
#include <ladybyte/image/export.h>
#include <ladybyte/image/image.h>

#include <filesystem>
#include <istream>

namespace ladybyte::image {

	/// @brief Decode or inspect images from memory, streams, or paths.
	class LADYBYTE_IMAGE_API ImageDecoder {
	public:
		// Decode from memory.

		/// @brief Decode encoded bytes from memory.
		[[nodiscard]]
		static core::Result<Image, ImageError> decode(std::span<const std::byte> data,
		                                              const DecodeOptions& options = {});

		// Decode from an IO stream.

		/// @brief Read from the current stream position to EOF and decode the
		/// image.
		[[nodiscard]]
		static core::Result<Image, ImageError> decode(std::istream& stream,
		                                              const DecodeOptions& options = {});

		// Decode from a filesystem path.

		/// @brief Read and decode an image from a filesystem path.
		[[nodiscard]]
		static core::Result<Image, ImageError> load(const std::filesystem::path& path,
		                                            const DecodeOptions& options = {});

		// Read information without fully decoding pixels.

		/// @brief Probe a memory buffer without fully decoding the pixels.
		[[nodiscard]]
		static core::Result<ImageFileInfo, ImageError> probe(std::span<const std::byte> data,
		                                                     const DecodeLimits& limits = {});

		/// @brief Read a bounded input stream to EOF and probe its encoded
		/// metadata.
		[[nodiscard]]
		static core::Result<ImageFileInfo, ImageError> probe(std::istream& stream,
		                                                     const DecodeLimits& limits = {});

		/// @brief Read a bounded file and probe its encoded metadata.
		[[nodiscard]]
		static core::Result<ImageFileInfo, ImageError> probe(const std::filesystem::path& path,
		                                                     const DecodeLimits& limits = {});

		// Capabilities.

		/// @brief Return whether the requested container is supported.
		[[nodiscard]]
		static bool supports(ImageFormat format) noexcept;
	};

}  // namespace ladybyte::image
