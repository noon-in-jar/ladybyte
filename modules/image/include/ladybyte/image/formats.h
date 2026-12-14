/// @file
#pragma once

#include <ladybyte/image/export.h>
#include <ladybyte/image/image_format.h>
#include <ladybyte/image/pixel_format.h>

namespace ladybyte::image {

	/// @brief Features supported for one codec direction.
	struct CodecCapabilities {
		/// @brief Whether this codec direction is available.
		bool supported = false;

		/// @brief Whether the codec can handle alpha.
		bool supports_alpha = false;
		/// @brief Whether the codec supports high dynamic range samples.
		bool supports_hdr = false;
		/// @brief Whether a supported variant handles 16-bit integer samples.
		bool supports_16bit = false;
		/// @brief Whether the codec exposes multiple frames.
		bool supports_animation = false;
	};

	/// @brief Decode and encode features for one container format.
	struct FormatCapabilities {
		/// @brief Container described by the capabilities.
		ImageFormat format = ImageFormat::Unknown;

		/// @brief Features available for decoding.
		CodecCapabilities decoding;
		/// @brief Features available for encoding.
		CodecCapabilities encoding;
	};

	/// @brief Return the available formats and their codec capabilities.
	[[nodiscard]]
	LADYBYTE_IMAGE_API std::span<const FormatCapabilities>
					   supported_formats() noexcept;

	/// @brief Return codec features for the given container.
	[[nodiscard]]
	LADYBYTE_IMAGE_API
		FormatCapabilities format_capabilities(ImageFormat format) noexcept;

	/// @brief Return whether the format can be decoded.
	[[nodiscard]]
	LADYBYTE_IMAGE_API bool can_decode(ImageFormat format) noexcept;

	/// @brief Return whether the format can be encoded.
	[[nodiscard]]
	LADYBYTE_IMAGE_API bool can_encode(ImageFormat format) noexcept;

	/// @brief Return whether the format can be decoded.
	[[nodiscard]]
	LADYBYTE_IMAGE_API bool can_decode(ImageFormat format,
									   PixelFormat output_format) noexcept;

	/// @brief Return whether the format can be encoded.
	[[nodiscard]]
	LADYBYTE_IMAGE_API bool can_encode(ImageFormat format,
									   PixelFormat input_format) noexcept;

} // namespace ladybyte::image
