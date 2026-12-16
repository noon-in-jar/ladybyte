#include <ladybyte/image/image_format.h>

#include <array>

namespace ladybyte::image {
	namespace {
		struct FormatName {
			std::string_view name, mime, extension;
		};

		constexpr std::array<FormatName, 10> names{{{"Unknown", "", ""},
		                                            {"PNG", "image/png", "png"},
		                                            {"JPEG", "image/jpeg", "jpg"},
		                                            {"BMP", "image/bmp", "bmp"},
		                                            {"TGA", "image/x-tga", "tga"},
		                                            {"GIF", "image/gif", "gif"},
		                                            {"PSD", "image/vnd.adobe.photoshop", "psd"},
		                                            {"HDR", "image/vnd.radiance", "hdr"},
		                                            {"PIC", "image/x-pic", "pic"},
		                                            {"PNM", "image/x-portable-anymap", "pnm"}}};

		const FormatName& name_for(ImageFormat format) {
			const auto index = static_cast<unsigned>(format);
			return names[index < names.size() ? index : 0];
		}

		bool extension_is(std::string_view extension, std::string_view lower) {
			if (extension.size() != lower.size()) {
				return false;
			}
			for (std::size_t i = 0; i < lower.size(); ++i) {
				const auto c = extension[i];
				if ((c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c) != lower[i]) {
					return false;
				}
			}
			return true;
		}
	}  // namespace

	std::string_view to_string(ImageFormat format) noexcept {
		return name_for(format).name;
	}

	std::string_view mime_type(ImageFormat format) noexcept {
		return name_for(format).mime;
	}

	std::string_view file_extension(ImageFormat format) noexcept {
		return name_for(format).extension;
	}

	ImageFormat format_from_extension(std::string_view extension) noexcept {
		if (extension.starts_with('.')) {
			extension.remove_prefix(1);
		}
		for (unsigned i = 1; i < names.size(); ++i) {
			if (extension_is(extension, names[i].extension)) {
				return static_cast<ImageFormat>(i);
			}
		}
		if (extension_is(extension, "jpeg") || extension_is(extension, "jpe")) {
			return ImageFormat::Jpeg;
		}
		if (extension_is(extension, "pgm") || extension_is(extension, "ppm")) {
			return ImageFormat::Pnm;
		}
		return ImageFormat::Unknown;
	}
}  // namespace ladybyte::image
