/// @file
#pragma once

#include <cstddef>
#include <cstdint>
#include <ladybyte/image/export.h>
#include <span>
#include <string_view>

namespace ladybyte::image {

	/// @brief Encoded image container format.
	enum class ImageFormat : std::uint8_t {
		Unknown = 0,

		Png,
		Jpeg,
		Bmp,
		Tga,
		Gif,
		Psd,
		Hdr,
		Pic,
		Pnm
	};

	/// @brief Return the display name for the value.
	[[nodiscard]]
	LADYBYTE_IMAGE_API std::string_view to_string(ImageFormat format) noexcept;

	/// @brief Return the media type, or an empty string for an unknown format.
	[[nodiscard]]
	LADYBYTE_IMAGE_API std::string_view mime_type(ImageFormat format) noexcept;

	/// @brief Return the canonical lowercase extension without a leading dot.
	[[nodiscard]]
	LADYBYTE_IMAGE_API std::string_view
					   file_extension(ImageFormat format) noexcept;

	/// @brief Parse an extension with an optional leading dot, ignoring ASCII
	/// case.
	[[nodiscard]]
	LADYBYTE_IMAGE_API
		ImageFormat format_from_extension(std::string_view extension) noexcept;

	/// @brief Identify the container using signatures and bounded header
	/// inspection.
	[[nodiscard]]
	LADYBYTE_IMAGE_API
		ImageFormat detect_format(std::span<const std::byte> data) noexcept;

} // namespace ladybyte::image
