#include <ladybyte/image/image_operations.h>

#include <algorithm>
#include <array>

namespace ladybyte::image {
	core::Result<void, ImageError> fill(MutableImageView image, std::span<const std::byte> pixel) {
		if (!image) {
			return std::unexpected(ImageError::InvalidImage);
		}
		if (pixel.size() != bytes_per_pixel(image.pixel_format())) {
			return std::unexpected(ImageError::InvalidBufferSize);
		}
		std::array<std::byte, 16> value;
		std::ranges::copy(pixel, value.begin());
		for (std::uint32_t y = 0; y < image.height(); ++y) {
			auto row = image.row(y);
			for (std::size_t offset = 0; offset < row.size(); offset += pixel.size()) {
				std::copy_n(value.begin(), pixel.size(), row.begin() + offset);
			}
		}
		return {};
	}

	core::Result<void, ImageError> fill_region(MutableImageView image,
	                                           const ImageRegion& region,
	                                           std::span<const std::byte> pixel) {
		return image.subview(region.x, region.y, region.width, region.height)
		    .and_then([pixel](MutableImageView view) {
			    return fill(view, pixel);
		    });
	}

	core::Result<void, ImageError> clear(MutableImageView image) {
		if (!image) {
			return std::unexpected(ImageError::InvalidImage);
		}
		for (std::uint32_t y = 0; y < image.height(); ++y) {
			std::ranges::fill(image.row(y), std::byte{});
		}
		return {};
	}
}  // namespace ladybyte::image
