#include <ladybyte/image/detail/components.h>
#include <ladybyte/image/detail/layout.h>
#include <ladybyte/image/image_operations.h>

#include <array>

namespace ladybyte::image {
	namespace {
		bool grayscale(ChannelModel model) {
			return model == ChannelModel::Grayscale || model == ChannelModel::GrayscaleAlpha;
		}

		bool blue_first(PixelFormat format) {
			return format == PixelFormat::BGR8 || format == PixelFormat::BGRA8;
		}

		float transfer(float value, ColorSpace target) {
			if (target == ColorSpace::LinearSRGB) {
				return value <= 0.04045f ? value / 12.92f
				                         : std::pow((value + 0.055f) / 1.055f, 2.4f);
			}
			return value <= 0.0031308f ? value * 12.92f
			                           : 1.055f * std::pow(value, 1.0f / 2.4f) - 0.055f;
		}

		void convert_pixels(ImageView source, MutableImageView destination) {
			const auto in = pixel_format_info(source.pixel_format());
			const auto out = pixel_format_info(destination.pixel_format());
			const auto src = source.info();
			const auto dst = destination.info();
			const bool color_change = src.color_space != dst.color_space;
			const bool preserve_premultiplied = !color_change &&
			                                    src.alpha_mode == AlphaMode::Premultiplied &&
			                                    dst.alpha_mode == AlphaMode::Premultiplied;
			for (std::uint32_t y = 0; y < src.height; ++y) {
				const auto target_y = src.origin == dst.origin ? y : src.height - y - 1;
				for (std::uint32_t x = 0; x < src.width; ++x) {
					const auto input = source.pixel(x, y);
					const auto output = destination.pixel(x, target_y);
					std::array<float, 3> color{};
					const unsigned components = in.channels - src.has_alpha();
					for (unsigned c = 0; c < components; ++c) {
						color[c] = detail::read_component(input, in.bytes_per_channel, c);
					}
					if (blue_first(src.pixel_format)) {
						std::swap(color[0], color[2]);
					}
					if (grayscale(src.channel_model)) {
						color[1] = color[2] = color[0];
					}
					const float alpha =
					    src.has_alpha()
					        ? detail::read_component(input, in.bytes_per_channel, in.channels - 1)
					        : 1.0f;
					for (auto& sample : color) {
						if (!preserve_premultiplied && src.alpha_mode == AlphaMode::Premultiplied) {
							sample = alpha == 0 ? 0 : sample / alpha;
						}
						if (color_change) {
							sample = transfer(sample, dst.color_space);
						}
						if (!preserve_premultiplied && dst.alpha_mode == AlphaMode::Premultiplied) {
							sample = alpha == 0 ? 0 : sample * alpha;
						}
					}
					if (grayscale(dst.channel_model) && !grayscale(src.channel_model) &&
					    components > 1) {
						color[0] = 0.2126f * color[0] + 0.7152f * color[1] + 0.0722f * color[2];
					}
					if (blue_first(dst.pixel_format)) {
						std::swap(color[0], color[2]);
					}
					for (unsigned c = 0; c < out.channels - static_cast<unsigned>(dst.has_alpha());
					     ++c) {
						detail::write_component(output, out.bytes_per_channel, c, color[c]);
					}
					if (dst.has_alpha()) {
						detail::write_component(
						    output, out.bytes_per_channel, out.channels - 1, alpha);
					}
				}
			}
		}
	}  // namespace

	core::Result<Image, ImageError> convert(ImageView source, PixelFormat target) {
		ConversionOptions options;
		options.pixel_format = target;
		return convert(source, options);
	}

	core::Result<Image, ImageError> convert(ImageView source, const ConversionOptions& options) {
		if (!source) {
			return std::unexpected(ImageError::InvalidImage);
		}
		auto info = source.info();
		if (options.pixel_format != PixelFormat::Unknown) {
			info.pixel_format = options.pixel_format;
		}
		if (options.channel_model != ChannelModel::Unknown) {
			info.channel_model = options.channel_model;
		} else if (channel_count(info.pixel_format) != channel_count(source.pixel_format())) {
			info.channel_model =
			    detail::model_for(info.pixel_format, grayscale(source.channel_model()));
		}
		if (options.color_space != ColorSpace::Unknown) {
			info.color_space = options.color_space;
		}
		const auto default_alpha =
		    info.has_alpha() ? (source.info().has_alpha() ? info.alpha_mode : AlphaMode::Straight)
			                 : AlphaMode::NoAlpha;
		info.alpha_mode = options.alpha_mode.value_or(default_alpha);
		if (info.color_space != source.color_space() &&
		    source.color_space() == ColorSpace::Unknown) {
			return std::unexpected(ImageError::InvalidColorSpace);
		}
		auto result = Image::create(info, {.zero_initialize = false});
		if (result) {
			if (compatible(source, result->const_view())) {
				(void)copy(source, result->view());
			} else {
				convert_pixels(source, result->view());
			}
		}
		return result;
	}

	core::Result<void, ImageError> convert(ImageView source, MutableImageView destination) {
		if (!source || !destination || source.width() != destination.width() ||
		    source.height() != destination.height()) {
			return std::unexpected(ImageError::InvalidImage);
		}
		if (compatible(source, destination)) {
			return copy(source, destination);
		}
		if (source.color_space() != destination.color_space() &&
		    (source.color_space() == ColorSpace::Unknown ||
		     destination.color_space() == ColorSpace::Unknown)) {
			return std::unexpected(ImageError::InvalidColorSpace);
		}
		auto result = Image::create(destination.info());
		if (!result) {
			return std::unexpected(result.error());
		}
		convert_pixels(source, result->view());
		return copy(result->const_view(), destination);
	}

	core::Result<Image, ImageError> convert_color_space(ImageView image, ColorSpace target) {
		if (target == ColorSpace::Unknown) {
			return std::unexpected(ImageError::InvalidColorSpace);
		}
		ConversionOptions options;
		options.color_space = target;
		return convert(image, options);
	}
}  // namespace ladybyte::image
