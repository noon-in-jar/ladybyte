/// @file
#pragma once

#include <ladybyte/image/export.h>

#include <cstdint>
#include <string_view>

namespace ladybyte::image {

	/// @brief Errors reported by image operations through Core results.
	enum class ImageError : std::uint16_t {
		None = 0,

		// Arguments and image representation.
		InvalidArgument,
		InvalidImage,
		InvalidDimensions,
		InvalidPixelFormat,
		InvalidChannelModel,
		InvalidColorSpace,
		InvalidAlphaMode,
		InvalidStride,
		InvalidBufferSize,
		InvalidRegion,

		// Format and operation support.
		UnknownFormat,
		UnsupportedFormat,
		UnsupportedPixelFormat,
		UnsupportedOperation,
		UnsupportedOption,

		// Resource limits.
		EmptyInput,
		InputTooLarge,
		DimensionLimitExceeded,
		MemoryLimitExceeded,
		IntegerOverflow,

		// Codec failures.
		DecodeFailed,
		EncodeFailed,
		CorruptedData,

		// Resource and IO failures.
		OutOfMemory,
		FileReadFailed,
		FileWriteFailed,
		StreamError,

		InternalError
	};

	/// @brief Return the display name for the value.
	[[nodiscard]]
	LADYBYTE_IMAGE_API std::string_view to_string(ImageError error) noexcept;

}  // namespace ladybyte::image
