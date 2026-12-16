#include <ladybyte/graphics/pixel_format.h>

#include <array>

namespace ladybyte::graphics {
	namespace {
		constexpr std::array names{"Unknown",
		                           "R8",
		                           "RG8",
		                           "RGB8",
		                           "RGBA8",
		                           "BGR8",
		                           "BGRA8",
		                           "R16",
		                           "RG16",
		                           "RGB16",
		                           "RGBA16",
		                           "R32F",
		                           "RG32F",
		                           "RGB32F",
		                           "RGBA32F",
		                           "ARGB8"};
	}

	PixelFormatInfo pixel_format_info(PixelFormat format) noexcept {
		if (format == PixelFormat::ARGB8) {
			return {format, 4, 1, 4, false, true};
		}
		const auto index = static_cast<unsigned>(format);
		if (index == 0 || index >= names.size()) {
			return {};
		}
		const unsigned size = index <= 6 ? 1 : index <= 10 ? 2 : 4;
		const unsigned channels = index <= 4    ? index
		                          : index <= 6  ? index - 2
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
			case AlphaMode::NoAlpha:
				return "None";
			case AlphaMode::Straight:
				return "Straight";
			case AlphaMode::Premultiplied:
				return "Premultiplied";
		}
		return "Unknown";
	}

}  // namespace ladybyte::graphics
