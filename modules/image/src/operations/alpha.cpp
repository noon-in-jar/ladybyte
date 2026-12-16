#include <ladybyte/image/detail/components.h>
#include <ladybyte/image/image_operations.h>

namespace ladybyte::image {
	namespace {
		void scale_alpha(MutableImageView image, AlphaMode target) {
			const auto size = bytes_per_channel(image.pixel_format());
			const auto colors = channel_count(image.pixel_format()) - 1;
			for (std::uint32_t y = 0; y < image.height(); ++y) {
				for (std::uint32_t x = 0; x < image.width(); ++x) {
					const auto pixel = image.pixel(x, y);
					const auto alpha = detail::read_component(pixel, size, colors);
					for (unsigned c = 0; c < colors; ++c) {
						const auto color = detail::read_component(pixel, size, c);
						const auto value = alpha == 0                           ? 0.0f
						                   : target == AlphaMode::Premultiplied ? color * alpha
						                                                        : color / alpha;
						detail::write_component(pixel, size, c, value);
					}
				}
			}
		}
	}  // namespace

	core::Result<void, ImageError> premultiply_alpha(Image& image) {
		if (!image || !image.has_alpha()) {
			return std::unexpected(ImageError::InvalidAlphaMode);
		}
		if (image.alpha_mode() == AlphaMode::Straight) {
			scale_alpha(image.view(), AlphaMode::Premultiplied);
			image.info_.alpha_mode = AlphaMode::Premultiplied;
		}
		return {};
	}

	core::Result<void, ImageError> unpremultiply_alpha(Image& image) {
		if (!image || !image.has_alpha()) {
			return std::unexpected(ImageError::InvalidAlphaMode);
		}
		if (image.alpha_mode() == AlphaMode::Premultiplied) {
			scale_alpha(image.view(), AlphaMode::Straight);
			image.info_.alpha_mode = AlphaMode::Straight;
		}
		return {};
	}

	core::Result<Image, ImageError> convert_alpha(ImageView image, AlphaMode target) {
		ConversionOptions options;
		options.alpha_mode = target;
		return convert(image, options);
	}
}  // namespace ladybyte::image
