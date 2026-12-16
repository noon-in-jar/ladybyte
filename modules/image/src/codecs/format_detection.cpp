#include <ladybyte/image/detail/codec.h>

namespace ladybyte::image {
	ImageFormat detail::detect_signature(std::span<const std::byte> data) noexcept {
		if (data.empty()) {
			return ImageFormat::Unknown;
		}
		const std::string_view bytes{reinterpret_cast<const char*>(data.data()), data.size()};
		if (bytes.starts_with("\x89PNG\r\n\x1a\n")) {
			return ImageFormat::Png;
		}
		if (bytes.starts_with("\xff\xd8\xff")) {
			return ImageFormat::Jpeg;
		}
		if (bytes.starts_with("BM")) {
			return ImageFormat::Bmp;
		}
		if (bytes.starts_with("GIF87a") || bytes.starts_with("GIF89a")) {
			return ImageFormat::Gif;
		}
		if (bytes.starts_with("8BPS")) {
			return ImageFormat::Psd;
		}
		if (bytes.starts_with("#?RADIANCE\n") || bytes.starts_with("#?RGBE\n")) {
			return ImageFormat::Hdr;
		}
		if (bytes.starts_with("\x53\x80\xf6\x34")) {
			return ImageFormat::Pic;
		}
		if (bytes.size() > 2 && (bytes.starts_with("P5") || bytes.starts_with("P6")) &&
		    std::string_view{" \r\n\t\v\f"}.find(bytes[2]) != std::string_view::npos) {
			return ImageFormat::Pnm;
		}
		return ImageFormat::Unknown;
	}

	ImageFormat detect_format(std::span<const std::byte> data) noexcept {
		return detail::codec().detect(data);
	}
}  // namespace ladybyte::image
