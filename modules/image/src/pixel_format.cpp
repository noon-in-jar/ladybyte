#include <ladybyte/image/detail/layout.h>

#include <limits>

namespace ladybyte::image {
	ChannelModel detail::model_for(PixelFormat format, bool grayscale) noexcept {
		switch (channel_count(format)) {
			case 1:
				return grayscale ? ChannelModel::Grayscale : ChannelModel::Red;
			case 2:
				return grayscale ? ChannelModel::GrayscaleAlpha : ChannelModel::RedGreen;
			case 3:
				return ChannelModel::RGB;
			case 4:
				return ChannelModel::RGBA;
			default:
				return ChannelModel::Unknown;
		}
	}

	ImageError detail::validate(const ImageInfo& info) noexcept {
		if (info.empty()) {
			return ImageError::InvalidDimensions;
		}
		if (!is_valid(info.pixel_format) || info.pixel_format == PixelFormat::ARGB8) {
			return ImageError::InvalidPixelFormat;
		}
		if (info.channel_model != model_for(info.pixel_format) &&
		    info.channel_model != model_for(info.pixel_format, true)) {
			return ImageError::InvalidChannelModel;
		}
		if (info.color_space > ColorSpace::LinearSRGB) {
			return ImageError::InvalidColorSpace;
		}
		if (info.alpha_mode > AlphaMode::Premultiplied ||
		    info.has_alpha() != (info.alpha_mode != AlphaMode::NoAlpha)) {
			return ImageError::InvalidAlphaMode;
		}
		if (info.origin > ImageOrigin::BottomLeft) {
			return ImageError::InvalidArgument;
		}
		return ImageError::None;
	}

	bool ImageInfo::is_valid() const noexcept {
		return detail::validate(*this) == ImageError::None;
	}

	bool ImageInfo::empty() const noexcept {
		return !width || !height;
	}

	bool ImageInfo::has_alpha() const noexcept {
		return channel_model == ChannelModel::RGBA || channel_model == ChannelModel::GrayscaleAlpha;
	}

	std::uint64_t ImageInfo::pixel_count() const noexcept {
		return std::uint64_t{width} * height;
	}

	std::uint64_t ImageInfo::minimum_row_size() const noexcept {
		return std::uint64_t{width} * bytes_per_pixel(pixel_format);
	}

	core::Result<std::uint64_t, ImageError> ImageInfo::minimum_size_bytes() const {
		if (const auto error = detail::validate(*this); error != ImageError::None) {
			return std::unexpected(error);
		}
		const auto row = minimum_row_size();
		if (row > std::numeric_limits<std::uint64_t>::max() / height) {
			return std::unexpected(ImageError::IntegerOverflow);
		}
		return row * height;
	}
}  // namespace ladybyte::image
