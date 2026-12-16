/// @file
#pragma once

#include <ladybyte/image/image_info.h>

namespace ladybyte::image {

	/// @brief PNG encoder configuration.
	struct PngEncodeOptions {
		/// @brief PNG compression setting from 0 through 9.
		std::uint8_t compression_level = 6;
	};

	/// @brief JPEG encoder configuration.
	struct JpegEncodeOptions {
		/// @brief JPEG quality from 1 through 100.
		std::uint8_t quality = 90;
	};

	/// @brief TGA encoder configuration.
	struct TgaEncodeOptions {
		/// @brief Enable RLE for TGA output.
		bool run_length_encoding = true;
	};

	/// @brief Controls whether encoding may discard alpha.
	enum class EncodeAlphaPolicy : std::uint8_t {
		RejectLoss = 0,
		Discard
	};

	/// @brief Output format, row origin, and codec options.
	struct EncodeOptions {
		/// @brief Container to write.
		ImageFormat format = ImageFormat::Png;

		/// @brief Source image corner written as the first logical output row.
		ImageOrigin output_origin = ImageOrigin::TopLeft;

		/// @brief Behavior when the target container cannot retain alpha.
		EncodeAlphaPolicy alpha_policy = EncodeAlphaPolicy::RejectLoss;

		/// @brief PNG-specific options.
		PngEncodeOptions png;
		/// @brief JPEG-specific options.
		JpegEncodeOptions jpeg;
		/// @brief TGA-specific options.
		TgaEncodeOptions tga;
	};

}  // namespace ladybyte::image
