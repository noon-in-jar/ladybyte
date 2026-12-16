/// @file
#pragma once

#include <ladybyte/core/memory/ownership.h>
#include <ladybyte/image/encode_options.h>
#include <ladybyte/image/export.h>
#include <ladybyte/image/image.h>

#include <filesystem>
#include <ostream>

namespace ladybyte::image {

	/// @brief Encode images into memory, streams, or files.
	class LADYBYTE_IMAGE_API ImageEncoder {
	public:
		// Encode into an owning byte buffer.

		/// @brief Encode pixels into an owning byte buffer.
		[[nodiscard]]
		static core::Result<core::memory::Buffer, ImageError>
		encode(ImageView image, const EncodeOptions& options = {});

		// Encode into an output stream.

		/// @brief Encode pixels and write the resulting bytes at the current
		/// stream position.
		[[nodiscard]]
		static core::Result<void, ImageError>
		encode(std::ostream& stream, ImageView image, const EncodeOptions& options = {});

		// Infer format from file extension.

		/// @brief Save using the format inferred from the path extension.
		[[nodiscard]]
		static core::Result<void, ImageError> save(const std::filesystem::path& path,
		                                           ImageView image);

		// Use explicitly selected format.

		/// @brief Save using the explicitly requested format.
		[[nodiscard]]
		static core::Result<void, ImageError>
		save(const std::filesystem::path& path, ImageView image, const EncodeOptions& options);

		// Capabilities.

		/// @brief Return whether the requested container is supported.
		[[nodiscard]]
		static bool supports(ImageFormat format) noexcept;
	};

}  // namespace ladybyte::image
