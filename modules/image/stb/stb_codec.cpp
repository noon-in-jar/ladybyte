#include "stb_codec.h"

#include <ladybyte/image/detail/layout.h>
#include <ladybyte/image/image_operations.h>

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstring>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {
	struct alignas(std::max_align_t) Block {
		Block* previous;
		Block* next;
		std::size_t size;
	};

	struct AllocationScope;
	thread_local AllocationScope* current_scope = nullptr;

	struct AllocationScope {
		AllocationScope()
		    : resource(std::pmr::get_default_resource()),
		      previous(current_scope) {
			current_scope = this;
		}

		~AllocationScope() {
			while (head) {
				auto* next = head->next;
				resource->deallocate(head, sizeof(Block) + head->size, alignof(Block));
				head = next;
			}
			current_scope = previous;
		}

		std::pmr::memory_resource* resource;
		AllocationScope* previous;
		Block* head{};
		bool allocation_failed{};
	};

	void* allocate_block(std::size_t size) {
		if (size > SIZE_MAX - sizeof(Block)) {
			throw std::bad_alloc{};
		}
		auto& head = current_scope->head;
		auto* block = std::construct_at(static_cast<Block*>(current_scope->resource->allocate(
		                                    sizeof(Block) + size, alignof(Block))),
		                                Block{nullptr, head, size});
		if (head) {
			head->previous = block;
		}
		head = block;
		return block + 1;
	}

	void release_block(void* pointer) {
		if (!pointer) {
			return;
		}
		auto* block = static_cast<Block*>(pointer) - 1;
		if (block->previous) {
			block->previous->next = block->next;
		} else {
			current_scope->head = block->next;
		}
		if (block->next) {
			block->next->previous = block->previous;
		}
		current_scope->resource->deallocate(block, sizeof(Block) + block->size, alignof(Block));
	}

	void* reallocate_block(void* pointer, std::size_t size) {
		auto* replacement = allocate_block(size);
		if (pointer) {
			const auto previous_size = (static_cast<Block*>(pointer) - 1)->size;
			std::memcpy(replacement, pointer, std::min(previous_size, size));
			release_block(pointer);
		}
		return replacement;
	}

	void* allocate_decoder(std::size_t size) noexcept {
		try {
			return allocate_block(size);
		} catch (const std::bad_alloc&) {
			current_scope->allocation_failed = true;
			return nullptr;
		}
	}

	void* reallocate_decoder(void* pointer, std::size_t size) noexcept {
		try {
			return reallocate_block(pointer, size);
		} catch (const std::bad_alloc&) {
			current_scope->allocation_failed = true;
			return nullptr;
		}
	}
}  // namespace

#include "stb_config.h"
#include "vendor/stb_image.h"
#include "vendor/stb_image_write.h"

namespace ladybyte::image::detail {
	namespace {
		constexpr CodecCapabilities ordinary{true};
		constexpr CodecCapabilities alpha{true, true};
		constexpr CodecCapabilities wide_alpha{true, true, false, true};
		constexpr CodecCapabilities wide{true, false, false, true};
		constexpr CodecCapabilities hdr{true, false, true};
		constexpr FormatCapabilities capabilities_table[] = {
		    {ImageFormat::Png, wide_alpha, alpha},
		    {ImageFormat::Jpeg, ordinary, ordinary},
		    {ImageFormat::Bmp, alpha, alpha},
		    {ImageFormat::Tga, alpha, alpha},
		    {ImageFormat::Gif, alpha, {}},
		    {ImageFormat::Psd, wide_alpha, {}},
		    {ImageFormat::Hdr, hdr, hdr},
		    {ImageFormat::Pnm, wide, {}},
		};

		ImageFormat stb_type(int type) {
			switch (type) {
				case STBI_type_jpeg:
					return ImageFormat::Jpeg;
				case STBI_type_png:
					return ImageFormat::Png;
				case STBI_type_gif:
					return ImageFormat::Gif;
				case STBI_type_bmp:
					return ImageFormat::Bmp;
				case STBI_type_psd:
					return ImageFormat::Psd;
				case STBI_type_pnm:
					return ImageFormat::Pnm;
				case STBI_type_hdr:
					return ImageFormat::Hdr;
				case STBI_type_tga:
					return ImageFormat::Tga;
			}
			return ImageFormat::Unknown;
		}

		const unsigned char* input_pointer(std::span<const std::byte> input) {
			return reinterpret_cast<const unsigned char*>(input.data());
		}

		PixelFormat native_format(unsigned channels, unsigned size) {
			constexpr PixelFormat formats[][4] = {
			    {PixelFormat::R8, PixelFormat::RG8, PixelFormat::RGB8, PixelFormat::RGBA8},
			    {PixelFormat::R16, PixelFormat::RG16, PixelFormat::RGB16, PixelFormat::RGBA16},
			    {PixelFormat::R32F, PixelFormat::RG32F, PixelFormat::RGB32F, PixelFormat::RGBA32F},
			};
			return formats[size == 4 ? 2 : size == 2 ? 1 : 0][channels - 1];
		}

		core::Result<void, ImageError> check_input(std::span<const std::byte> input,
		                                           const DecodeLimits& limits) {
			if (input.empty()) {
				return std::unexpected(ImageError::EmptyInput);
			}
			if (input.size() > limits.max_input_bytes || input.size() > INT_MAX) {
				return std::unexpected(ImageError::InputTooLarge);
			}
			return {};
		}

		core::Result<ImageFileInfo, ImageError> inspect(std::span<const std::byte> input,
		                                                const DecodeLimits& limits) {
			if (auto check = check_input(input, limits); !check) {
				return std::unexpected(check.error());
			}
			const auto signature = detect_signature(input);
			if (signature == ImageFormat::Pic) {
				return std::unexpected(ImageError::UnsupportedFormat);
			}
			const auto header =
			    stbi_info2_from_memory(input_pointer(input), static_cast<int>(input.size()));
			const auto format = stb_type(header.type);
			if (format == ImageFormat::Unknown) {
				return std::unexpected(signature == ImageFormat::Unknown
				                           ? ImageError::UnknownFormat
										   : ImageError::CorruptedData);
			}
			if (signature != ImageFormat::Unknown && signature != format) {
				return std::unexpected(ImageError::CorruptedData);
			}
			if (format == ImageFormat::Pnm && signature != ImageFormat::Pnm) {
				return std::unexpected(ImageError::UnsupportedFormat);
			}
			if (header.x <= 0 || header.y <= 0) {
				return std::unexpected(ImageError::InvalidDimensions);
			}
			const auto width = static_cast<std::uint32_t>(header.x);
			const auto height = static_cast<std::uint32_t>(header.y);
			if (width > limits.max_width || height > limits.max_height ||
			    width > STBI_MAX_DIMENSIONS || height > STBI_MAX_DIMENSIONS) {
				return std::unexpected(ImageError::DimensionLimitExceeded);
			}
			if (header.comp < 1 || header.comp > 4) {
				return std::unexpected(ImageError::CorruptedData);
			}
			const auto channels = static_cast<std::uint32_t>(header.comp);
			const bool is_hdr = header.is_hdr != 0;
			const auto native = native_format(channels, is_hdr ? 4 : header.is_16_bit ? 2 : 1);
			unsigned depth = 0;
			if (format == ImageFormat::Png && input.size() > 24) {
				depth = std::to_integer<unsigned>(input[24]);
			} else if (format == ImageFormat::Psd) {
				depth = header.is_16_bit ? 16 : 8;
			}
			return ImageFileInfo{width,
			                     height,
			                     format,
			                     native,
			                     model_for(native, true),
			                     ColorSpace::Unknown,
			                     channels,
			                     depth,
			                     channels == 2 || channels == 4,
			                     is_hdr};
		}

		core::Result<void, ImageError> validate_psd_payload(std::span<const std::byte> input,
		                                                    const ImageFileInfo& source) {
			auto number = [](std::span<const std::byte> bytes) {
				std::uint32_t value = 0;
				for (auto byte : bytes) {
					value = (value << 8) | std::to_integer<unsigned>(byte);
				}
				return value;
			};
			if (input.size() < 26) {
				return std::unexpected(ImageError::CorruptedData);
			}
			const auto channels = number(input.subspan(12, 2));
			if (channels < 3 || channels > 16) {
				return std::unexpected(ImageError::UnsupportedFormat);
			}
			auto remaining = input.subspan(26);
			for (unsigned section = 0; section < 3; ++section) {
				if (remaining.size() < 4) {
					return std::unexpected(ImageError::CorruptedData);
				}
				const auto size = number(remaining.first(4));
				remaining = remaining.subspan(4);
				if (size > remaining.size()) {
					return std::unexpected(ImageError::CorruptedData);
				}
				remaining = remaining.subspan(size);
			}
			if (remaining.size() < 2) {
				return std::unexpected(ImageError::CorruptedData);
			}
			const auto compression = number(remaining.first(2));
			remaining = remaining.subspan(2);
			if (compression == 0) {
				const auto required = std::uint64_t{source.width} * source.height * channels *
				                      (source.source_bit_depth / 8);
				if (required > remaining.size()) {
					return std::unexpected(ImageError::CorruptedData);
				}
			} else if (compression == 1 && source.source_bit_depth == 8) {
				const auto rows = std::uint64_t{source.height} * channels;
				if (rows > remaining.size() / 2) {
					return std::unexpected(ImageError::CorruptedData);
				}
				std::uint64_t packed_size = 0;
				for (std::size_t row = 0; row < rows; ++row) {
					packed_size += number(remaining.subspan(row * 2, 2));
				}
				if (packed_size > remaining.size() - rows * 2) {
					return std::unexpected(ImageError::CorruptedData);
				}
			} else {
				return std::unexpected(ImageError::UnsupportedFormat);
			}
			return {};
		}

		void buffer_callback(void* context, void* data, int size) {
			if (size <= 0) {
				return;
			}
			const auto* begin = static_cast<const std::byte*>(data);
			auto& output = *static_cast<core::memory::Buffer*>(context);
			output.insert(output.end(), begin, begin + size);
		}

		core::Result<std::optional<Image>, ImageError>
		prepare_encoding(ImageView source, const EncodeOptions& options) {
			const auto info = source.info();
			const auto components = channel_count(info.pixel_format);
			const bool hdr_output = options.format == ImageFormat::Hdr;
			const bool grayscale = info.channel_model == ChannelModel::Grayscale ||
			                       info.channel_model == ChannelModel::GrayscaleAlpha;
			unsigned output_channels = components;
			if (info.has_alpha() && !format_capabilities(options.format).encoding.supports_alpha) {
				if (options.alpha_policy == EncodeAlphaPolicy::RejectLoss) {
					return std::unexpected(ImageError::InvalidAlphaMode);
				}
				--output_channels;
			}
			if (!grayscale && components < 3) {
				output_channels = 3;
			}
			if (options.format == ImageFormat::Bmp && output_channels == 2) {
				output_channels = 4;
			}
			ConversionOptions conversion;
			conversion.pixel_format = native_format(output_channels, hdr_output ? 4 : 1);
			conversion.channel_model = model_for(conversion.pixel_format, grayscale);
			if (output_channels == 2 || output_channels == 4) {
				conversion.alpha_mode = AlphaMode::Straight;
			}

			if (info.pixel_format == conversion.pixel_format &&
			    info.channel_model == conversion.channel_model &&
			    info.alpha_mode == conversion.alpha_mode.value_or(AlphaMode::NoAlpha) &&
			    info.origin == options.output_origin &&
			    (source.is_contiguous() ||
			     (options.format == ImageFormat::Png && source.stride() <= INT_MAX))) {
				return std::nullopt;
			}

			auto image = convert(source, conversion);
			if (!image) {
				return std::unexpected(image.error());
			}
			if (auto result = convert_origin(*image, options.output_origin); !result) {
				return std::unexpected(result.error());
			}
			return std::optional<Image>{std::move(*image)};
		}
	}  // namespace

	std::span<const FormatCapabilities> StbCodec::capabilities() const noexcept {
		return capabilities_table;
	}

	ImageFormat StbCodec::detect(std::span<const std::byte> data) const noexcept {
		const auto signature = detect_signature(data);
		if (signature != ImageFormat::Unknown || data.size() < 18) {
			return signature;
		}
		stbi__context context;
		stbi__start_mem(&context, input_pointer(data), 18);
		stbi_info_res header{};
		return stbi__tga_info(&context, &header) && header.x > 0 && header.y > 0
		           ? ImageFormat::Tga
				   : ImageFormat::Unknown;
	}

	core::Result<ImageFileInfo, ImageError> StbCodec::probe(std::span<const std::byte> data,
	                                                        const DecodeLimits& limits) const {
		AllocationScope scratch;
		auto result = inspect(data, limits);
		if (scratch.allocation_failed) {
			return std::unexpected(ImageError::OutOfMemory);
		}
		if (result && std::uint64_t{result->width} * result->height >
		                  limits.max_decoded_bytes / bytes_per_pixel(result->native_pixel_format)) {
			return std::unexpected(ImageError::MemoryLimitExceeded);
		}
		return result;
	}

	core::Result<Image, ImageError> StbCodec::decode(std::span<const std::byte> data,
	                                                 const DecodeOptions& options) const {
		AllocationScope scratch;
		const auto source = inspect(data, options.limits);
		if (scratch.allocation_failed) {
			return std::unexpected(ImageError::OutOfMemory);
		}
		if (!source) {
			return std::unexpected(source.error());
		}
		if (options.format_hint != ImageFormat::Unknown && options.format_hint != source->format) {
			return std::unexpected(ImageError::InvalidArgument);
		}

		const auto requested = options.pixel_format == PixelFormat::Unknown
		                           ? source->native_pixel_format
		                           : options.pixel_format;
		if (!is_valid(requested) || requested == PixelFormat::ARGB8) {
			return std::unexpected(ImageError::InvalidPixelFormat);
		}
		const auto native = source->native_pixel_format;
		const auto count = std::uint64_t{source->width} * source->height;
		if (count > options.limits.max_decoded_bytes / bytes_per_pixel(requested)) {
			return std::unexpected(ImageError::MemoryLimitExceeded);
		}
		if (count > static_cast<unsigned>(INT_MAX) / bytes_per_pixel(native)) {
			return std::unexpected(ImageError::DimensionLimitExceeded);
		}

		if (source->format == ImageFormat::Psd) {
			if (auto result = validate_psd_payload(data, *source); !result) {
				return std::unexpected(result.error());
			}
		}

		int width{}, height{}, channels{};
		const auto* bytes = input_pointer(data);
		const auto size = static_cast<int>(data.size());
		void* pointer;
		if (source->is_hdr) {
			pointer = stbi_loadf_from_memory(
			    bytes, size, &width, &height, &channels, source->source_channels);
		} else if (bytes_per_channel(native) == 2) {
			pointer = stbi_load_16_from_memory(
			    bytes, size, &width, &height, &channels, source->source_channels);
		} else {
			pointer = stbi_load_from_memory(
			    bytes, size, &width, &height, &channels, source->source_channels);
		}

		const std::unique_ptr<void, decltype(&stbi_image_free)> storage(pointer, stbi_image_free);
		if (scratch.allocation_failed) {
			return std::unexpected(ImageError::OutOfMemory);
		}
		if (!storage) {
			return std::unexpected(ImageError::DecodeFailed);
		}
		if (width != static_cast<int>(source->width) ||
		    height != static_cast<int>(source->height)) {
			return std::unexpected(ImageError::CorruptedData);
		}

		ImageInfo info{source->width,
		               source->height,
		               native,
		               source->channel_model,
		               options.assumed_color_space,
		               source->has_alpha ? AlphaMode::Straight : AlphaMode::NoAlpha};
		const auto row = static_cast<std::size_t>(info.minimum_row_size());
		const auto view = ImageView::create(
		    {static_cast<const std::byte*>(storage.get()), row * info.height}, info, row);
		if (!view) {
			return std::unexpected(view.error());
		}

		auto image = requested == native ? Image::copy_from(*view) : convert(*view, requested);
		if (!image) {
			return image;
		}
		if (auto result = convert_origin(*image, options.origin); !result) {
			return std::unexpected(result.error());
		}
		if (options.premultiply_alpha && image->has_alpha()) {
			(void)premultiply_alpha(*image);
		}
		return image;
	}

	core::Result<core::memory::Buffer, ImageError>
	StbCodec::encode(ImageView source, const EncodeOptions& options) const {
		if (!source) {
			return std::unexpected(ImageError::InvalidImage);
		}
		if (!can_encode(options.format)) {
			return std::unexpected(ImageError::UnsupportedFormat);
		}
		if (!can_encode(options.format, source.pixel_format())) {
			return std::unexpected(ImageError::UnsupportedPixelFormat);
		}
		if (options.alpha_policy > EncodeAlphaPolicy::Discard ||
		    (options.format == ImageFormat::Png && options.png.compression_level > 9) ||
		    (options.format == ImageFormat::Jpeg &&
		     (options.jpeg.quality < 1 || options.jpeg.quality > 100))) {
			return std::unexpected(ImageError::UnsupportedOption);
		}
		// stb's encoder uses signed offsets and PNG grows temporary buffers
		// geometrically.
		if (source.pixel_count() > (INT_MAX / 32u) || source.width() > 65535 ||
		    source.height() > 65535) {
			return std::unexpected(ImageError::DimensionLimitExceeded);
		}

		const auto converted = prepare_encoding(source, options);
		if (!converted) {
			return std::unexpected(converted.error());
		}
		const auto image = *converted ? (*converted)->const_view() : source;
		const auto w = static_cast<int>(image.width());
		const auto h = static_cast<int>(image.height());
		const auto c = static_cast<int>(channel_count(image.pixel_format()));
		const auto* data = image.data();

		try {
			AllocationScope scratch;
			// MSVC's noexcept empty constructor can allocate an iterator
			// proxy in debug builds. The size constructor can propagate failure.
			const core::memory::Buffer::allocator_type allocator{scratch.resource};
			core::memory::Buffer output(0, allocator);
			static std::mutex encoder_settings;
			const std::lock_guard lock(encoder_settings);
			int written = 0;
			switch (options.format) {
				case ImageFormat::Png:
					stbi_write_png_compression_level = options.png.compression_level;
					written = stbi_write_png_to_func(
					    buffer_callback, &output, w, h, c, data, static_cast<int>(image.stride()));
					break;
				case ImageFormat::Jpeg:
					written = stbi_write_jpg_to_func(
					    buffer_callback, &output, w, h, c, data, options.jpeg.quality);
					break;
				case ImageFormat::Bmp:
					written = stbi_write_bmp_to_func(buffer_callback, &output, w, h, c, data);
					break;
				case ImageFormat::Tga:
					stbi_write_tga_with_rle = options.tga.run_length_encoding;
					written = stbi_write_tga_to_func(buffer_callback, &output, w, h, c, data);
					break;
				case ImageFormat::Hdr: {
					std::pmr::vector<float> components(image.size_bytes() / sizeof(float));
					std::memcpy(components.data(), data, image.size_bytes());
					if (!std::ranges::all_of(components, [](float value) {
						    return std::isfinite(value) && value >= 0;
					    })) {
						return std::unexpected(ImageError::InvalidArgument);
					}
					written = stbi_write_hdr_to_func(
					    buffer_callback, &output, w, h, c, components.data());
					break;
				}
				default:
					break;
			}
			if (!written || output.empty()) {
				return std::unexpected(ImageError::EncodeFailed);
			}
			return core::Result<core::memory::Buffer, ImageError>(
			    std::in_place, std::move(output), allocator);
		} catch (const std::bad_alloc&) {
			return std::unexpected(ImageError::OutOfMemory);
		} catch (const std::length_error&) {
			return std::unexpected(ImageError::IntegerOverflow);
		}
	}
}  // namespace ladybyte::image::detail
