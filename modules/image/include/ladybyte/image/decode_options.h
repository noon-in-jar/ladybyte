/// @file
#pragma once

#include <ladybyte/image/image_info.h>

namespace ladybyte::image {

	/// @brief Limits applied to encoded input and output storage.
	struct DecodeLimits {
		/// @brief Maximum accepted width in pixels.
		std::uint32_t max_width = 16384;
		/// @brief Maximum accepted height in pixels.
		std::uint32_t max_height = 16384;

		/// @brief Maximum encoded bytes read from any source.
		std::uint64_t max_input_bytes = 128ULL * 1024ULL * 1024ULL;

		/// @brief Maximum bytes in the final pixel representation. Codec
		/// scratch allocations are additional.
		std::uint64_t max_decoded_bytes = 256ULL * 1024ULL * 1024ULL;
	};

	/// @brief Requested output representation and decode limits.
	struct DecodeOptions {
		/// @brief Requested output storage. Unknown preserves the native
		/// representation.
		PixelFormat pixel_format = PixelFormat::Unknown;

		/// @brief Expected container format. A hint must agree with detection.
		ImageFormat format_hint = ImageFormat::Unknown;

		/// @brief Color space assigned to the decoded samples without
		/// transforming them.
		ColorSpace assumed_color_space = ColorSpace::Unknown;

		/// @brief Corner corresponding to the first decoded row.
		ImageOrigin origin = ImageOrigin::TopLeft;

		/// @brief Multiply color samples by alpha after decoding when alpha is
		/// present.
		bool premultiply_alpha = false;

		/// @brief Resource limits for the decode.
		DecodeLimits limits;
	};

}  // namespace ladybyte::image
