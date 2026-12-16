#include <ladybyte/image/detail/codec.h>

#include <algorithm>
#include <array>
#include <climits>
#include <fstream>
#include <stdexcept>

namespace ladybyte::image {
	namespace {
		core::Result<core::memory::Buffer, ImageError> read_input(std::istream& stream,
		                                                          const DecodeLimits& limits) {
			core::memory::Buffer input;
			std::array<char, 8192> chunk;
			const auto limit = std::min<std::uint64_t>(INT_MAX, limits.max_input_bytes);
			try {
				while (true) {
					const auto request =
					    std::min<std::uint64_t>(chunk.size(), limit - input.size() + 1);
					try {
						stream.read(chunk.data(), static_cast<std::streamsize>(request));
					} catch (const std::ios_base::failure&) {
						if (!stream.eof() || stream.bad()) {
							return std::unexpected(ImageError::StreamError);
						}
					}
					if (stream.bad() || (stream.fail() && !stream.eof())) {
						return std::unexpected(ImageError::StreamError);
					}
					const auto count = static_cast<std::size_t>(stream.gcount());
					if (count > limit - input.size()) {
						return std::unexpected(ImageError::InputTooLarge);
					}
					const auto bytes = std::as_bytes(std::span{chunk}.first(count));
					input.insert(input.end(), bytes.begin(), bytes.end());
					if (stream.eof()) {
						return input;
					}
				}
			} catch (const std::bad_alloc&) {
				return std::unexpected(ImageError::OutOfMemory);
			} catch (const std::length_error&) {
				return std::unexpected(ImageError::InputTooLarge);
			} catch (...) {
				return std::unexpected(ImageError::StreamError);
			}
		}
	}  // namespace

	core::Result<Image, ImageError> ImageDecoder::decode(std::span<const std::byte> data,
	                                                     const DecodeOptions& options) {
		return detail::codec().decode(data, options);
	}

	core::Result<Image, ImageError> ImageDecoder::decode(std::istream& stream,
	                                                     const DecodeOptions& options) {
		return read_input(stream, options.limits).and_then([&](const auto& data) {
			return decode(data, options);
		});
	}

	core::Result<Image, ImageError> ImageDecoder::load(const std::filesystem::path& path,
	                                                   const DecodeOptions& options) {
		std::ifstream file(path, std::ios::binary);
		if (!file) {
			return std::unexpected(ImageError::FileReadFailed);
		}
		auto result = decode(file, options);
		if (!result && result.error() == ImageError::StreamError) {
			return std::unexpected(ImageError::FileReadFailed);
		}
		return result;
	}

	core::Result<ImageFileInfo, ImageError> ImageDecoder::probe(std::span<const std::byte> data,
	                                                            const DecodeLimits& limits) {
		return detail::codec().probe(data, limits);
	}

	core::Result<ImageFileInfo, ImageError> ImageDecoder::probe(std::istream& stream,
	                                                            const DecodeLimits& limits) {
		return read_input(stream, limits).and_then([&](const auto& data) {
			return probe(data, limits);
		});
	}

	core::Result<ImageFileInfo, ImageError> ImageDecoder::probe(const std::filesystem::path& path,
	                                                            const DecodeLimits& limits) {
		std::ifstream file(path, std::ios::binary);
		if (!file) {
			return std::unexpected(ImageError::FileReadFailed);
		}
		auto result = probe(file, limits);
		if (!result && result.error() == ImageError::StreamError) {
			return std::unexpected(ImageError::FileReadFailed);
		}
		return result;
	}

	bool ImageDecoder::supports(ImageFormat format) noexcept {
		return can_decode(format);
	}
}  // namespace ladybyte::image
