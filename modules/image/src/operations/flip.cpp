#include <ladybyte/image/image_operations.h>

#include <algorithm>

namespace ladybyte::image {
	core::Result<void, ImageError> flip_vertical(MutableImageView image) {
		if (!image) {
			return std::unexpected(ImageError::InvalidImage);
		}
		for (std::uint32_t y = 0; y < image.height() / 2; ++y) {
			std::ranges::swap_ranges(image.row(y), image.row(image.height() - y - 1));
		}
		return {};
	}

	core::Result<void, ImageError> flip_horizontal(MutableImageView image) {
		if (!image) {
			return std::unexpected(ImageError::InvalidImage);
		}
		for (std::uint32_t y = 0; y < image.height(); ++y) {
			for (std::uint32_t x = 0; x < image.width() / 2; ++x) {
				std::ranges::swap_ranges(image.pixel(x, y), image.pixel(image.width() - x - 1, y));
			}
		}
		return {};
	}

	core::Result<Image, ImageError> flipped_vertical(ImageView image) {
		auto result = Image::copy_from(image);
		if (result) {
			(void)flip_vertical(result->view());
		}
		return result;
	}

	core::Result<Image, ImageError> flipped_horizontal(ImageView image) {
		auto result = Image::copy_from(image);
		if (result) {
			(void)flip_horizontal(result->view());
		}
		return result;
	}

	core::Result<void, ImageError> convert_origin(Image& image, ImageOrigin target) {
		if (target > ImageOrigin::BottomLeft) {
			return std::unexpected(ImageError::InvalidArgument);
		}
		if (!image) {
			return std::unexpected(ImageError::InvalidImage);
		}
		if (image.origin() != target) {
			(void)flip_vertical(image.view());
			image.info_.origin = target;
		}
		return {};
	}
}  // namespace ladybyte::image
