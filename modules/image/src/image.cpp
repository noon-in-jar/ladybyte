#include <ladybyte/core/memory/primitives.h>
#include <ladybyte/image/detail/layout.h>
#include <ladybyte/image/image.h>

#include <algorithm>
#include <utility>

namespace ladybyte::image {
	namespace memory = core::memory;

	void Image::StorageDeleter::operator()(std::byte* pointer) const noexcept {
		resource->deallocate(pointer, size, alignment);
	}

	Image::~Image() = default;

	Image::Image(Image&& other) noexcept
	    : info_(std::exchange(other.info_, {})),
	      stride_(std::exchange(other.stride_, 0)),
	      buffer_(std::move(other.buffer_)) {}

	Image& Image::operator=(Image&& other) noexcept {
		if (this != &other) {
			buffer_ = std::move(other.buffer_);
			info_ = std::exchange(other.info_, {});
			stride_ = std::exchange(other.stride_, 0);
		}
		return *this;
	}

	core::Result<Image, ImageError> Image::create(const ImageInfo& info,
	                                              const ImageCreateOptions& options) {
		if (const auto error = detail::validate(info); error != ImageError::None) {
			return std::unexpected(error);
		}
		if (!memory::validAlignment(options.row_alignment)) {
			return std::unexpected(ImageError::InvalidStride);
		}
		const auto row = info.minimum_row_size();
		if (row > SIZE_MAX) {
			return std::unexpected(ImageError::IntegerOverflow);
		}
		const auto alignment =
		    std::max(options.row_alignment, std::size_t{bytes_per_channel(info.pixel_format)});
		const auto stride = memory::alignUp(static_cast<std::size_t>(row), alignment);
		const auto size = stride ? memory::checkedMultiply(*stride, info.height) : std::nullopt;
		if (!size) {
			return std::unexpected(ImageError::IntegerOverflow);
		}

		Image result;
		auto* resource = std::pmr::get_default_resource();
		try {
			auto* pointer = static_cast<std::byte*>(resource->allocate(*size, alignment));
			result.buffer_ = decltype(buffer_)(pointer, StorageDeleter{resource, *size, alignment});
		} catch (const std::bad_alloc&) {
			return std::unexpected(ImageError::OutOfMemory);
		}
		if (options.zero_initialize) {
			memory::zero(result.buffer_.get(), *size);
		}
		result.info_ = info;
		result.stride_ = *stride;
		return result;
	}

	core::Result<Image, ImageError> Image::create(std::uint32_t width,
	                                              std::uint32_t height,
	                                              PixelFormat format,
	                                              const ImageCreateOptions& options) {
		ImageInfo info{width, height, format, detail::model_for(format)};
		if (info.has_alpha()) {
			info.alpha_mode = AlphaMode::Straight;
		}
		return create(info, options);
	}

	core::Result<Image, ImageError> Image::copy_from(ImageView source,
	                                                 const ImageCreateOptions& options) {
		auto output = create(source.info(), options);
		if (!output) {
			return output;
		}
		for (std::uint32_t y = 0; y < source.height(); ++y) {
			std::ranges::copy(source.row(y), output->row(y).begin());
		}
		return output;
	}

	core::Result<Image, ImageError> Image::clone() const {
		return empty() ? core::Result<Image, ImageError>{Image{}} : copy_from(view());
	}

	MutableImageView Image::view() noexcept {
		return empty() ? MutableImageView{} : *MutableImageView::create(pixels(), info_, stride_);
	}

	ImageView Image::view() const noexcept {
		return empty() ? ImageView{} : *ImageView::create(pixels(), info_, stride_);
	}

	ImageView Image::const_view() const noexcept {
		return view();
	}

	void Image::reset() noexcept {
		*this = Image{};
	}

	void Image::swap(Image& other) noexcept {
		std::swap(*this, other);
	}

	std::uint32_t Image::width() const noexcept {
		return info_.width;
	}

	std::uint32_t Image::height() const noexcept {
		return info_.height;
	}

	PixelFormat Image::pixel_format() const noexcept {
		return info_.pixel_format;
	}

	ChannelModel Image::channel_model() const noexcept {
		return info_.channel_model;
	}

	ColorSpace Image::color_space() const noexcept {
		return info_.color_space;
	}

	AlphaMode Image::alpha_mode() const noexcept {
		return info_.alpha_mode;
	}

	ImageOrigin Image::origin() const noexcept {
		return info_.origin;
	}

	const ImageInfo& Image::info() const noexcept {
		return info_;
	}

	std::size_t Image::stride() const noexcept {
		return stride_;
	}

	std::size_t Image::row_size_bytes() const noexcept {
		return static_cast<std::size_t>(info_.minimum_row_size());
	}

	std::uint64_t Image::pixel_count() const noexcept {
		return info_.pixel_count();
	}

	std::size_t Image::size_bytes() const noexcept {
		return buffer_ ? buffer_.get_deleter().size : 0;
	}

	bool Image::empty() const noexcept {
		return !buffer_;
	}

	bool Image::is_valid() const noexcept {
		return !empty();
	}

	bool Image::is_contiguous() const noexcept {
		return !empty() && stride() == row_size_bytes();
	}

	std::span<const std::byte> Image::pixels() const noexcept {
		return {buffer_.get(), size_bytes()};
	}

	const std::byte* Image::data() const noexcept {
		return buffer_.get();
	}

	std::uint32_t Image::bytes_per_pixel() const noexcept {
		return image::bytes_per_pixel(pixel_format());
	}

	std::uint32_t Image::channels() const noexcept {
		return channel_count(pixel_format());
	}

	bool Image::has_alpha() const noexcept {
		return info_.has_alpha();
	}

	Image::operator bool() const noexcept {
		return is_valid();
	}

	std::byte* Image::data() noexcept {
		return buffer_.get();
	}

	std::span<std::byte> Image::pixels() noexcept {
		return {buffer_.get(), size_bytes()};
	}

	std::span<std::byte> Image::row(std::uint32_t y) {
		return view().row(y);
	}

	std::span<const std::byte> Image::row(std::uint32_t y) const {
		return view().row(y);
	}

	std::span<std::byte> Image::pixel(std::uint32_t x, std::uint32_t y) {
		return view().pixel(x, y);
	}

	std::span<const std::byte> Image::pixel(std::uint32_t x, std::uint32_t y) const {
		return view().pixel(x, y);
	}
}  // namespace ladybyte::image
