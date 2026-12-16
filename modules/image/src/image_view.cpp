#include <ladybyte/image/detail/layout.h>
#include <ladybyte/image/image_view.h>

namespace ladybyte::image {

	core::Result<ImageView, ImageError> ImageView::create(std::span<const std::byte> pixels,
	                                                      const ImageInfo& info,
	                                                      std::size_t stride) {
		if (const auto error = detail::validate(info); error != ImageError::None) {
			return std::unexpected(error);
		}
		ImageView result;
		result.info_ = info;
		result.stride_ = stride;
		result.pixels_ = pixels;
		const auto buffer = result.pixel_buffer();
		switch (buffer.validate()) {
			case graphics::PixelBufferError::Valid:
				break;
			case graphics::PixelBufferError::InvalidLayout:
			case graphics::PixelBufferError::Misaligned:
				return std::unexpected(ImageError::InvalidArgument);
			case graphics::PixelBufferError::InvalidStride:
				return std::unexpected(ImageError::InvalidStride);
			case graphics::PixelBufferError::Overflow:
				return std::unexpected(ImageError::IntegerOverflow);
			case graphics::PixelBufferError::TooSmall:
				return std::unexpected(ImageError::InvalidBufferSize);
		}
		result.pixels_ = pixels.first((info.height - 1) * stride +
		                              static_cast<std::size_t>(buffer.layout.row_size_bytes()));
		return result;
	}

	std::span<const std::byte> ImageView::row(std::uint32_t y) const {
		return y < height() ? pixels_.subspan(y * stride(), row_size_bytes())
		                    : std::span<const std::byte>{};
	}

	std::span<const std::byte> ImageView::pixel(std::uint32_t x, std::uint32_t y) const {
		if (x >= width() || y >= height()) {
			return {};
		}
		const auto size = bytes_per_pixel(pixel_format());
		return row(y).subspan(static_cast<std::size_t>(x) * size, size);
	}

	core::Result<ImageView, ImageError>
	ImageView::subview(std::uint32_t x, std::uint32_t y, std::uint32_t w, std::uint32_t h) const {
		if (!w || !h || x >= width() || y >= height() || w > width() - x || h > height() - y) {
			return std::unexpected(ImageError::InvalidRegion);
		}
		auto info = info_;
		info.width = w;
		info.height = h;
		return create(pixels_.subspan(y * stride_ + static_cast<std::size_t>(x) *
		                                                bytes_per_pixel(pixel_format())),
		              info,
		              stride_);
	}

	core::Result<MutableImageView, ImageError> MutableImageView::create(std::span<std::byte> pixels,
	                                                                    const ImageInfo& info,
	                                                                    std::size_t stride) {
		const auto view = ImageView::create(pixels, info, stride);
		if (!view) {
			return std::unexpected(view.error());
		}
		MutableImageView result;
		result.view_ = *view;
		result.pixels_ = pixels.first(view->size_bytes());
		return result;
	}

	std::span<std::byte> MutableImageView::row(std::uint32_t y) const {
		return y < height() ? pixels_.subspan(y * stride(), row_size_bytes())
		                    : std::span<std::byte>{};
	}

	std::span<std::byte> MutableImageView::pixel(std::uint32_t x, std::uint32_t y) const {
		if (x >= width() || y >= height()) {
			return {};
		}
		const auto size = bytes_per_pixel(pixel_format());
		return row(y).subspan(static_cast<std::size_t>(x) * size, size);
	}

	core::Result<MutableImageView, ImageError> MutableImageView::subview(std::uint32_t x,
	                                                                     std::uint32_t y,
	                                                                     std::uint32_t w,
	                                                                     std::uint32_t h) const {
		const auto region = view_.subview(x, y, w, h);
		if (!region) {
			return std::unexpected(region.error());
		}
		return create(pixels_.subspan(static_cast<std::size_t>(region->data() - pixels_.data())),
		              region->info(),
		              stride());
	}

	ImageView MutableImageView::as_const() const noexcept {
		return view_;
	}

	MutableImageView::operator ImageView() const noexcept {
		return view_;
	}

	std::uint32_t ImageView::width() const noexcept {
		return info_.width;
	}

	std::uint32_t ImageView::height() const noexcept {
		return info_.height;
	}

	PixelFormat ImageView::pixel_format() const noexcept {
		return info_.pixel_format;
	}

	ChannelModel ImageView::channel_model() const noexcept {
		return info_.channel_model;
	}

	ColorSpace ImageView::color_space() const noexcept {
		return info_.color_space;
	}

	AlphaMode ImageView::alpha_mode() const noexcept {
		return info_.alpha_mode;
	}

	ImageOrigin ImageView::origin() const noexcept {
		return info_.origin;
	}

	const ImageInfo& ImageView::info() const noexcept {
		return info_;
	}

	std::size_t ImageView::stride() const noexcept {
		return stride_;
	}

	std::size_t ImageView::row_size_bytes() const noexcept {
		return static_cast<std::size_t>(info_.minimum_row_size());
	}

	std::uint64_t ImageView::pixel_count() const noexcept {
		return info_.pixel_count();
	}

	std::size_t ImageView::size_bytes() const noexcept {
		return pixels_.size();
	}

	bool ImageView::empty() const noexcept {
		return pixels_.empty();
	}

	bool ImageView::is_valid() const noexcept {
		return !empty();
	}

	bool ImageView::is_contiguous() const noexcept {
		return !empty() && stride() == row_size_bytes();
	}

	std::span<const std::byte> ImageView::pixels() const noexcept {
		return pixels_;
	}

	const std::byte* ImageView::data() const noexcept {
		return pixels_.data();
	}

	std::uint32_t MutableImageView::width() const noexcept {
		return view_.width();
	}

	std::uint32_t MutableImageView::height() const noexcept {
		return view_.height();
	}

	PixelFormat MutableImageView::pixel_format() const noexcept {
		return view_.pixel_format();
	}

	ChannelModel MutableImageView::channel_model() const noexcept {
		return view_.channel_model();
	}

	ColorSpace MutableImageView::color_space() const noexcept {
		return view_.color_space();
	}

	AlphaMode MutableImageView::alpha_mode() const noexcept {
		return view_.alpha_mode();
	}

	ImageOrigin MutableImageView::origin() const noexcept {
		return view_.origin();
	}

	const ImageInfo& MutableImageView::info() const noexcept {
		return view_.info();
	}

	std::size_t MutableImageView::stride() const noexcept {
		return view_.stride();
	}

	std::size_t MutableImageView::row_size_bytes() const noexcept {
		return view_.row_size_bytes();
	}

	std::uint64_t MutableImageView::pixel_count() const noexcept {
		return view_.pixel_count();
	}

	std::size_t MutableImageView::size_bytes() const noexcept {
		return view_.size_bytes();
	}

	bool MutableImageView::empty() const noexcept {
		return view_.empty();
	}

	bool MutableImageView::is_valid() const noexcept {
		return view_.is_valid();
	}

	bool MutableImageView::is_contiguous() const noexcept {
		return view_.is_contiguous();
	}

	std::byte* MutableImageView::data() const noexcept {
		return pixels_.data();
	}

	std::span<std::byte> MutableImageView::pixels() const noexcept {
		return pixels_;
	}

	ImageView::operator bool() const noexcept {
		return is_valid();
	}

	MutableImageView::operator bool() const noexcept {
		return is_valid();
	}
}  // namespace ladybyte::image
