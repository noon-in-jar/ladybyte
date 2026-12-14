#include <ladybyte/image/detail/layout.h>

#include <array>
#include <limits>

namespace ladybyte::image {
	namespace {
		constexpr std::array names{"Unknown", "R8",		"RG8",	  "RGB8",
								   "RGBA8",	  "BGR8",	"BGRA8",  "R16",
								   "RG16",	  "RGB16",	"RGBA16", "R32F",
								   "RG32F",	  "RGB32F", "RGBA32F"};
	}

	PixelFormatInfo pixel_format_info(PixelFormat format) noexcept {
		const auto index = static_cast<unsigned>(format);
		if (index == 0 || index >= names.size())
			return {};
		const unsigned size		= index <= 6 ? 1 : index <= 10 ? 2 : 4;
		const unsigned channels = index <= 4	? index
								  : index <= 6	? index - 2
								  : index <= 10 ? index - 6
												: index - 10;
		return {format,
				static_cast<std::uint8_t>(channels),
				static_cast<std::uint8_t>(size),
				static_cast<std::uint8_t>(size * channels),
				size == 4,
				size != 4};
	}

	std::uint32_t channel_count(PixelFormat f) noexcept {
		return pixel_format_info(f).channels;
	}
	std::uint32_t bytes_per_channel(PixelFormat f) noexcept {
		return pixel_format_info(f).bytes_per_channel;
	}
	std::uint32_t bytes_per_pixel(PixelFormat f) noexcept {
		return pixel_format_info(f).bytes_per_pixel;
	}
	std::uint32_t bits_per_pixel(PixelFormat f) noexcept {
		return 8 * bytes_per_pixel(f);
	}
	bool is_floating_point(PixelFormat f) noexcept {
		return pixel_format_info(f).floating_point;
	}
	bool is_normalized(PixelFormat f) noexcept {
		return pixel_format_info(f).normalized;
	}
	bool is_valid(PixelFormat f) noexcept {
		return channel_count(f) != 0;
	}

	std::string_view to_string(PixelFormat f) noexcept {
		const auto index = static_cast<unsigned>(f);
		return index < names.size() ? names[index] : names[0];
	}

	std::string_view to_string(ColorSpace space) noexcept {
		switch (space) {
			case ColorSpace::SRGB:
				return "sRGB";
			case ColorSpace::LinearSRGB:
				return "Linear sRGB";
			default:
				return "Unknown";
		}
	}

	std::string_view to_string(AlphaMode mode) noexcept {
		switch (mode) {
			case AlphaMode::None:
				return "None";
			case AlphaMode::Straight:
				return "Straight";
			case AlphaMode::Premultiplied:
				return "Premultiplied";
		}
		return "Unknown";
	}

	ChannelModel detail::model_for(PixelFormat format,
								   bool		   grayscale) noexcept {
		switch (channel_count(format)) {
			case 1:
				return grayscale ? ChannelModel::Grayscale : ChannelModel::Red;
			case 2:
				return grayscale ? ChannelModel::GrayscaleAlpha
								 : ChannelModel::RedGreen;
			case 3:
				return ChannelModel::RGB;
			case 4:
				return ChannelModel::RGBA;
			default:
				return ChannelModel::Unknown;
		}
	}

	ImageError detail::validate(const ImageInfo &info) noexcept {
		if (info.empty())
			return ImageError::InvalidDimensions;
		const auto channels = channel_count(info.pixel_format);
		if (!channels)
			return ImageError::InvalidPixelFormat;
		if (info.channel_model != model_for(info.pixel_format) &&
			info.channel_model != model_for(info.pixel_format, true))
			return ImageError::InvalidChannelModel;
		if (info.color_space > ColorSpace::LinearSRGB)
			return ImageError::InvalidColorSpace;
		if (info.alpha_mode > AlphaMode::Premultiplied ||
			info.has_alpha() != (info.alpha_mode != AlphaMode::None))
			return ImageError::InvalidAlphaMode;
		if (info.origin > ImageOrigin::BottomLeft)
			return ImageError::InvalidArgument;
		return ImageError::None;
	}

	bool ImageInfo::is_valid() const noexcept {
		return detail::validate(*this) == ImageError::None;
	}
	bool ImageInfo::empty() const noexcept {
		return !width || !height;
	}
	bool ImageInfo::has_alpha() const noexcept {
		return channel_model == ChannelModel::RGBA ||
			   channel_model == ChannelModel::GrayscaleAlpha;
	}
	std::uint64_t ImageInfo::pixel_count() const noexcept {
		return std::uint64_t{width} * height;
	}
	std::uint64_t ImageInfo::minimum_row_size() const noexcept {
		return std::uint64_t{width} * bytes_per_pixel(pixel_format);
	}
	core::Result<std::uint64_t, ImageError>
	ImageInfo::minimum_size_bytes() const {
		if (const auto error = detail::validate(*this);
			error != ImageError::None)
			return std::unexpected(error);
		const auto row = minimum_row_size();
		if (row > std::numeric_limits<std::uint64_t>::max() / height)
			return std::unexpected(ImageError::IntegerOverflow);
		return row * height;
	}
} // namespace ladybyte::image
