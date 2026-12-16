#include <ladybyte/image/detail/codec.h>

#include <fstream>
#include <limits>

namespace ladybyte::image {
	namespace {
		core::Result<void, ImageError> write_output(std::ostream& stream,
		                                            const core::memory::Buffer& buffer) {
			if (buffer.size() >
			    static_cast<std::uintmax_t>(std::numeric_limits<std::streamsize>::max())) {
				return std::unexpected(ImageError::IntegerOverflow);
			}
			try {
				stream.write(reinterpret_cast<const char*>(buffer.data()),
				             static_cast<std::streamsize>(buffer.size()));
				if (stream) {
					return {};
				}
			} catch (const std::bad_alloc&) {
				return std::unexpected(ImageError::OutOfMemory);
			} catch (...) {
				return std::unexpected(ImageError::StreamError);
			}
			return std::unexpected(ImageError::StreamError);
		}
	}  // namespace

	core::Result<core::memory::Buffer, ImageError>
	ImageEncoder::encode(ImageView image, const EncodeOptions& options) {
		return detail::codec().encode(image, options);
	}

	core::Result<void, ImageError>
	ImageEncoder::encode(std::ostream& stream, ImageView image, const EncodeOptions& options) {
		return encode(image, options).and_then([&](const auto& buffer) {
			return write_output(stream, buffer);
		});
	}

	core::Result<void, ImageError> ImageEncoder::save(const std::filesystem::path& path,
	                                                  ImageView image) {
		EncodeOptions options;
		options.format = format_from_extension(path.extension().string());
		if (options.format == ImageFormat::Unknown) {
			return std::unexpected(ImageError::UnknownFormat);
		}
		return save(path, image, options);
	}

	core::Result<void, ImageError> ImageEncoder::save(const std::filesystem::path& path,
	                                                  ImageView image,
	                                                  const EncodeOptions& options) {
		const auto bytes = encode(image, options);
		if (!bytes) {
			return std::unexpected(bytes.error());
		}
		std::ofstream file(path, std::ios::binary);
		if (!file || !write_output(file, *bytes)) {
			return std::unexpected(ImageError::FileWriteFailed);
		}
		file.close();
		if (!file) {
			return std::unexpected(ImageError::FileWriteFailed);
		}
		return {};
	}

	bool ImageEncoder::supports(ImageFormat format) noexcept {
		return can_encode(format);
	}
}  // namespace ladybyte::image
