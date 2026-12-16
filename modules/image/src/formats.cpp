#include <ladybyte/image/detail/codec.h>

namespace ladybyte::image {
	std::span<const FormatCapabilities> supported_formats() noexcept {
		return detail::codec().capabilities();
	}

	FormatCapabilities format_capabilities(ImageFormat format) noexcept {
		for (const auto& entry : supported_formats()) {
			if (entry.format == format) {
				return entry;
			}
		}
		return {format, {}, {}};
	}

	bool can_decode(ImageFormat format) noexcept {
		return format_capabilities(format).decoding.supported;
	}

	bool can_encode(ImageFormat format) noexcept {
		return format_capabilities(format).encoding.supported;
	}

	bool can_decode(ImageFormat format, PixelFormat output) noexcept {
		return can_decode(format) && (output == PixelFormat::Unknown ||
		                              (is_valid(output) && output != PixelFormat::ARGB8));
	}

	bool can_encode(ImageFormat format, PixelFormat input) noexcept {
		const auto info = pixel_format_info(input);
		return can_encode(format) && input != PixelFormat::ARGB8 &&
		       (format == ImageFormat::Hdr ? info.floating_point : info.bytes_per_channel == 1);
	}
}  // namespace ladybyte::image
