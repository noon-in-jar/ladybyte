/// @file
#pragma once

#include <ladybyte/core/result.h>
#include <ladybyte/graphics/pixel_buffer.h>
#include <ladybyte/image/alpha_mode.h>
#include <ladybyte/image/color_space.h>
#include <ladybyte/image/export.h>
#include <ladybyte/image/image_error.h>
#include <ladybyte/image/image_format.h>
#include <ladybyte/image/pixel_format.h>

namespace ladybyte::image {

	// Distinguishes channel storage from channel interpretation.
	// For example, RG8 may represent two independent channels
	// or a grayscale image with alpha.

	/// @brief Semantic interpretation of the stored components.
	enum class ChannelModel : std::uint8_t {
		Unknown = 0,
		Red,
		RedGreen,
		Grayscale,
		GrayscaleAlpha,
		RGB,
		RGBA
	};

	/// @brief Image corner corresponding to the first stored row.
	using ImageOrigin = graphics::Origin;

	/// @brief Dimensions and interpretation of an in-memory image.
	struct LADYBYTE_IMAGE_API ImageInfo {
		/// @brief Width in pixels.
		std::uint32_t width = 0;
		/// @brief Height in pixels.
		std::uint32_t height = 0;

		/// @brief Interleaved component storage.
		PixelFormat pixel_format = PixelFormat::Unknown;
		/// @brief Semantic interpretation of the components.
		ChannelModel channel_model = ChannelModel::Unknown;

		/// @brief Color transfer function, when known.
		ColorSpace color_space = ColorSpace::Unknown;
		/// @brief Relationship between alpha and color components.
		AlphaMode alpha_mode = AlphaMode::NoAlpha;
		/// @brief Corner associated with the first stored row.
		ImageOrigin origin = ImageOrigin::TopLeft;

		/// @brief Return whether the representation is usable.
		[[nodiscard]]
		bool is_valid() const noexcept;

		/// @brief Return whether the image has no pixels.
		[[nodiscard]]
		bool empty() const noexcept;

		/// @brief Return whether the channel model includes alpha.
		[[nodiscard]]
		bool has_alpha() const noexcept;

		/// @brief Return the number of pixels, excluding padding.
		[[nodiscard]]
		std::uint64_t pixel_count() const noexcept;

		/// @brief Return the unpadded width in bytes.
		[[nodiscard]]
		std::uint64_t minimum_row_size() const noexcept;

		/// @brief Return tightly packed storage requirements, or an error for
		/// invalid metadata or overflow.
		[[nodiscard]]
		core::Result<std::uint64_t, ImageError> minimum_size_bytes() const;
	};

	/// @brief Metadata observable from an encoded image header.
	struct ImageFileInfo {
		/// @brief Width in pixels.
		std::uint32_t width = 0;
		/// @brief Height in pixels.
		std::uint32_t height = 0;

		/// @brief Detected encoded container.
		ImageFormat format = ImageFormat::Unknown;
		/// @brief In-memory component layout used by the decoder.
		PixelFormat native_pixel_format = PixelFormat::Unknown;
		/// @brief Semantic interpretation of the components.
		ChannelModel channel_model = ChannelModel::Unknown;
		/// @brief Color transfer function, when known.
		ColorSpace color_space = ColorSpace::Unknown;

		/// @brief Number of channels reported by the codec.
		std::uint32_t source_channels = 0;

		/// @brief Encoded component depth in bits, or zero when unavailable.
		std::uint32_t source_bit_depth = 0;

		/// @brief Whether the codec reports alpha.
		bool has_alpha = false;
		/// @brief Whether the source uses high dynamic range samples.
		bool is_hdr = false;
	};

}  // namespace ladybyte::image
