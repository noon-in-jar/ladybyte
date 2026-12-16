#include <ladybyte/image/image_operations.h>

#include <algorithm>
#include <functional>

namespace ladybyte::image {
	bool compatible(ImageView lhs, ImageView rhs) noexcept {
		return lhs && rhs && lhs.width() == rhs.width() && lhs.height() == rhs.height() &&
		       lhs.pixel_format() == rhs.pixel_format() &&
		       lhs.channel_model() == rhs.channel_model() && lhs.alpha_mode() == rhs.alpha_mode() &&
		       lhs.color_space() == rhs.color_space() && lhs.origin() == rhs.origin();
	}

	bool equal_pixels(ImageView lhs, ImageView rhs) noexcept {
		if (!compatible(lhs, rhs)) {
			return false;
		}
		for (std::uint32_t y = 0; y < lhs.height(); ++y) {
			if (!std::ranges::equal(lhs.row(y), rhs.row(y))) {
				return false;
			}
		}
		return true;
	}

	core::Result<void, ImageError> copy(ImageView source, MutableImageView destination) {
		if (!compatible(source, destination)) {
			return std::unexpected(ImageError::InvalidImage);
		}
		if (source.data() == destination.data() && source.stride() == destination.stride()) {
			return {};
		}
		const std::less<const std::byte*> less;
		if (less(source.data(), destination.data() + destination.size_bytes()) &&
		    less(destination.data(), source.data() + source.size_bytes())) {
			return std::unexpected(ImageError::InvalidRegion);
		}
		for (std::uint32_t y = 0; y < source.height(); ++y) {
			std::ranges::copy(source.row(y), destination.row(y).begin());
		}
		return {};
	}

	core::Result<void, ImageError> copy_region(ImageView source,
	                                           const ImageRegion& region,
	                                           MutableImageView destination,
	                                           std::uint32_t x,
	                                           std::uint32_t y) {
		auto from = source.subview(region.x, region.y, region.width, region.height);
		auto to = destination.subview(x, y, region.width, region.height);
		if (!from || !to) {
			return std::unexpected(ImageError::InvalidRegion);
		}
		return copy(*from, *to);
	}
}  // namespace ladybyte::image
