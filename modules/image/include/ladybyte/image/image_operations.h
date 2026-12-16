/// @file
#pragma once

#include <ladybyte/image/export.h>
#include <ladybyte/image/image.h>

#include <optional>

namespace ladybyte::image {

	/// @brief Rectangular region in stored pixel coordinates.
	struct ImageRegion {
		/// @brief Starting column in stored coordinates.
		std::uint32_t x = 0;
		/// @brief Starting row in stored coordinates.
		std::uint32_t y = 0;
		/// @brief Width of the region in pixels.
		std::uint32_t width = 0;
		/// @brief Height of the region in pixels.
		std::uint32_t height = 0;
	};

	/// @brief Requested pixel storage and interpretation for conversion.
	struct ConversionOptions {
		/// @brief Output storage, or Unknown to preserve it.
		PixelFormat pixel_format = PixelFormat::Unknown;

		/// @brief Output interpretation, or Unknown to infer it from the source
		/// and output formats.
		ChannelModel channel_model = ChannelModel::Unknown;

		/// @brief Output color space, or Unknown to preserve the source.
		ColorSpace color_space = ColorSpace::Unknown;

		/// @brief Output alpha representation. An unset value preserves alpha
		/// where compatible.
		std::optional<AlphaMode> alpha_mode;
	};

	// Pixel format conversion.

	/// @brief Copy the image into the requested component layout.
	[[nodiscard]]
	LADYBYTE_IMAGE_API core::Result<Image, ImageError> convert(ImageView source,
	                                                           PixelFormat target);

	/// @brief Copy the image and apply the requested component, alpha and color
	/// transformations.
	[[nodiscard]]
	LADYBYTE_IMAGE_API core::Result<Image, ImageError> convert(ImageView source,
	                                                           const ConversionOptions& options);

	/// @brief Convert into a destination of the same dimensions, respecting
	/// both origins.
	[[nodiscard]]
	LADYBYTE_IMAGE_API core::Result<void, ImageError> convert(ImageView source,
	                                                          MutableImageView destination);

	// Copying.

	/// @brief Copy active pixels between compatible views.
	/// @return InvalidRegion if storage overlaps, unless the views describe the
	/// same pixels.
	[[nodiscard]]
	LADYBYTE_IMAGE_API core::Result<void, ImageError> copy(ImageView source,
	                                                       MutableImageView destination);

	/// @brief Copy a stored rectangle between compatible views.
	[[nodiscard]]
	LADYBYTE_IMAGE_API core::Result<void, ImageError> copy_region(ImageView source,
	                                                              const ImageRegion& source_region,
	                                                              MutableImageView destination,
	                                                              std::uint32_t destination_x,
	                                                              std::uint32_t destination_y);

	// Cropping.

	/// @brief Return an owning copy of an in-bounds rectangle.
	[[nodiscard]]
	LADYBYTE_IMAGE_API core::Result<Image, ImageError> crop(ImageView source,
	                                                        const ImageRegion& region);

	// Flipping.

	// These operations transform pixel contents without
	// changing the image origin metadata.

	/// @brief Reverse the order of stored rows in place.
	[[nodiscard]]
	LADYBYTE_IMAGE_API core::Result<void, ImageError> flip_vertical(MutableImageView image);

	/// @brief Reverse pixels within each row in place.
	[[nodiscard]]
	LADYBYTE_IMAGE_API core::Result<void, ImageError> flip_horizontal(MutableImageView image);

	/// @brief Return a copy with the stored rows reversed.
	[[nodiscard]]
	LADYBYTE_IMAGE_API core::Result<Image, ImageError> flipped_vertical(ImageView image);

	/// @brief Return a copy with the pixels reversed across each row.
	[[nodiscard]]
	LADYBYTE_IMAGE_API core::Result<Image, ImageError> flipped_horizontal(ImageView image);

	// Origin conversion.

	// Reorders rows and updates origin metadata while
	// preserving the logical image appearance.

	/// @brief Reverse rows and update origin metadata to preserve appearance.
	[[nodiscard]]
	LADYBYTE_IMAGE_API core::Result<void, ImageError> convert_origin(Image& image,
	                                                                 ImageOrigin target);

	// Filling and clearing.

	/// @brief Write the supplied pixel value across the entire view.
	[[nodiscard]]
	LADYBYTE_IMAGE_API core::Result<void, ImageError> fill(MutableImageView image,
	                                                       std::span<const std::byte> pixel);

	/// @brief Write the supplied pixel value to an in-bounds rectangle.
	[[nodiscard]]
	LADYBYTE_IMAGE_API core::Result<void, ImageError> fill_region(MutableImageView image,
	                                                              const ImageRegion& region,
	                                                              std::span<const std::byte> pixel);

	/// @brief Set the active pixel bytes to zero.
	[[nodiscard]]
	LADYBYTE_IMAGE_API core::Result<void, ImageError> clear(MutableImageView image);

	// Alpha operations.

	/// @brief Multiply color components by alpha and update the alpha mode.
	[[nodiscard]]
	LADYBYTE_IMAGE_API core::Result<void, ImageError> premultiply_alpha(Image& image);

	/// @brief Restore straight alpha, with zero color for fully transparent
	/// pixels.
	[[nodiscard]]
	LADYBYTE_IMAGE_API core::Result<void, ImageError> unpremultiply_alpha(Image& image);

	/// @brief Copy pixels with the requested alpha representation.
	[[nodiscard]]
	LADYBYTE_IMAGE_API core::Result<Image, ImageError> convert_alpha(ImageView image,
	                                                                 AlphaMode target);

	// Color space operations.

	// Initially support explicit sRGB <-> LinearSRGB
	// conversion only. Do not claim ICC profile support.

	/// @brief Copy pixels and apply the sRGB or linear sRGB transfer function,
	/// preserving alpha.
	[[nodiscard]]
	LADYBYTE_IMAGE_API core::Result<Image, ImageError> convert_color_space(ImageView image,
	                                                                       ColorSpace target);

	// Comparison.

	/// @brief Compare active pixel bytes in compatible views.
	[[nodiscard]]
	LADYBYTE_IMAGE_API bool equal_pixels(ImageView lhs, ImageView rhs) noexcept;

	/// @brief Return whether dimensions and pixel interpretation match.
	[[nodiscard]]
	LADYBYTE_IMAGE_API bool compatible(ImageView lhs, ImageView rhs) noexcept;

}  // namespace ladybyte::image
