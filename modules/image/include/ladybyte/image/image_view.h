/// @file
#pragma once

#include <ladybyte/image/export.h>
#include <ladybyte/image/image_info.h>

#include <cstddef>
#include <span>

namespace ladybyte::image {

	class MutableImageView;

	/// @brief Borrowed read-only pixels. Keep the underlying storage alive and
	/// stationary.
	class LADYBYTE_IMAGE_API ImageView {
	public:
		/// @brief Construct an empty view.
		ImageView() noexcept = default;

		/// @brief Borrow pixels after validating their metadata, stride and
		/// byte capacity.
		/// @note The span ends after the final active row, excluding its
		/// trailing padding.
		[[nodiscard]]
		static core::Result<ImageView, ImageError>
		create(std::span<const std::byte> pixels, const ImageInfo& info, std::size_t stride);

		// Information.

		/// @brief Return the image metadata.
		[[nodiscard]]
		const ImageInfo& info() const noexcept;

		/// @brief Return the width in pixels.
		[[nodiscard]]
		std::uint32_t width() const noexcept;

		/// @brief Return the height in pixels.
		[[nodiscard]]
		std::uint32_t height() const noexcept;

		/// @brief Return the component layout.
		[[nodiscard]]
		PixelFormat pixel_format() const noexcept;

		/// @brief Return the interpretation of the components.
		[[nodiscard]]
		ChannelModel channel_model() const noexcept;

		/// @brief Return the color transfer function metadata.
		[[nodiscard]]
		ColorSpace color_space() const noexcept;

		/// @brief Return the alpha representation.
		[[nodiscard]]
		AlphaMode alpha_mode() const noexcept;

		/// @brief Return the corner associated with the first stored row.
		[[nodiscard]]
		ImageOrigin origin() const noexcept;

		/// @brief Return the distance in bytes between consecutive stored rows.
		[[nodiscard]]
		std::size_t stride() const noexcept;

		/// @brief Return the number of pixel bytes per row.
		[[nodiscard]]
		std::size_t row_size_bytes() const noexcept;

		/// @brief Return the size of the exposed storage in bytes, including
		/// any padding in that span.
		[[nodiscard]]
		std::size_t size_bytes() const noexcept;

		/// @brief Return the number of pixels, excluding padding.
		[[nodiscard]]
		std::uint64_t pixel_count() const noexcept;

		// Memory access.

		/// @brief Borrow a pointer to the start of pixel storage.
		[[nodiscard]]
		const std::byte* data() const noexcept;

		/// @brief Borrow the storage span, including any padding in the span.
		[[nodiscard]]
		std::span<const std::byte> pixels() const noexcept;

		/// @brief Borrow the same storage through the shared graphics contract.
		[[nodiscard]] graphics::PixelBuffer pixel_buffer() const noexcept {
			return {{width(),
			         height(),
			         stride(),
			         pixel_format(),
			         color_space(),
			         alpha_mode(),
			         origin()},
			        pixels_};
		}

		/// @brief Borrow just the pixel bytes of a stored row. An invalid index
		/// returns an empty span.
		[[nodiscard]]
		std::span<const std::byte> row(std::uint32_t y) const;

		/// @brief Borrow one pixel in stored coordinates. An invalid coordinate
		/// returns an empty span.
		[[nodiscard]]
		std::span<const std::byte> pixel(std::uint32_t x, std::uint32_t y) const;

		// Subregions.

		/// @brief Borrow an in-bounds region with the original stride and
		/// origin.
		[[nodiscard]]
		core::Result<ImageView, ImageError>
		subview(std::uint32_t x, std::uint32_t y, std::uint32_t width, std::uint32_t height) const;

		// State.

		/// @brief Return whether the image has no pixels.
		[[nodiscard]]
		bool empty() const noexcept;

		/// @brief Return whether the representation is usable.
		[[nodiscard]]
		bool is_valid() const noexcept;

		/// @brief Return whether rows are tightly packed.
		[[nodiscard]]
		bool is_contiguous() const noexcept;

		/// @brief Return whether the image is usable.
		[[nodiscard]]
		explicit operator bool() const noexcept;

	private:
		std::span<const std::byte> pixels_;
		ImageInfo info_;
		std::size_t stride_{};
	};

	/// @brief Borrowed writable pixels. Keep the underlying storage alive and
	/// stationary.
	class LADYBYTE_IMAGE_API MutableImageView {
	public:
		/// @brief Construct an empty view.
		MutableImageView() noexcept = default;

		/// @brief Borrow pixels after validating their metadata, stride and
		/// byte capacity.
		/// @note The span ends after the final active row, excluding its
		/// trailing padding.
		[[nodiscard]]
		static core::Result<MutableImageView, ImageError>
		create(std::span<std::byte> pixels, const ImageInfo& info, std::size_t stride);

		// Information.

		/// @brief Return the image metadata.
		[[nodiscard]]
		const ImageInfo& info() const noexcept;

		/// @brief Return the width in pixels.
		[[nodiscard]]
		std::uint32_t width() const noexcept;

		/// @brief Return the height in pixels.
		[[nodiscard]]
		std::uint32_t height() const noexcept;

		/// @brief Return the component layout.
		[[nodiscard]]
		PixelFormat pixel_format() const noexcept;

		/// @brief Return the interpretation of the components.
		[[nodiscard]]
		ChannelModel channel_model() const noexcept;

		/// @brief Return the color transfer function metadata.
		[[nodiscard]]
		ColorSpace color_space() const noexcept;

		/// @brief Return the alpha representation.
		[[nodiscard]]
		AlphaMode alpha_mode() const noexcept;

		/// @brief Return the corner associated with the first stored row.
		[[nodiscard]]
		ImageOrigin origin() const noexcept;

		/// @brief Return the distance in bytes between consecutive stored rows.
		[[nodiscard]]
		std::size_t stride() const noexcept;

		/// @brief Return the number of pixel bytes per row.
		[[nodiscard]]
		std::size_t row_size_bytes() const noexcept;

		/// @brief Return the size of the exposed storage in bytes, including
		/// any padding in that span.
		[[nodiscard]]
		std::size_t size_bytes() const noexcept;

		/// @brief Return the number of pixels, excluding padding.
		[[nodiscard]]
		std::uint64_t pixel_count() const noexcept;

		// Memory access.

		/// @brief Borrow a pointer to the start of pixel storage.
		[[nodiscard]]
		std::byte* data() const noexcept;

		/// @brief Borrow the storage span, including any padding in the span.
		[[nodiscard]]
		std::span<std::byte> pixels() const noexcept;

		/// @brief Borrow the same storage through the shared graphics contract.
		[[nodiscard]] graphics::MutablePixelBuffer pixel_buffer() const noexcept {
			return {view_.pixel_buffer().layout, pixels_};
		}

		/// @brief Borrow just the pixel bytes of a stored row. An invalid index
		/// returns an empty span.
		[[nodiscard]]
		std::span<std::byte> row(std::uint32_t y) const;

		/// @brief Borrow one pixel in stored coordinates. An invalid coordinate
		/// returns an empty span.
		[[nodiscard]]
		std::span<std::byte> pixel(std::uint32_t x, std::uint32_t y) const;

		// Subregions.

		/// @brief Borrow an in-bounds region with the original stride and
		/// origin.
		[[nodiscard]]
		core::Result<MutableImageView, ImageError>
		subview(std::uint32_t x, std::uint32_t y, std::uint32_t width, std::uint32_t height) const;

		// Conversion.

		/// @brief Borrow a read-only view over the same storage.
		[[nodiscard]]
		ImageView as_const() const noexcept;

		/// @brief Borrow a read-only view over the same storage.
		[[nodiscard]]
		operator ImageView() const noexcept;

		// State.

		/// @brief Return whether the image has no pixels.
		[[nodiscard]]
		bool empty() const noexcept;

		/// @brief Return whether the representation is usable.
		[[nodiscard]]
		bool is_valid() const noexcept;

		/// @brief Return whether rows are tightly packed.
		[[nodiscard]]
		bool is_contiguous() const noexcept;

		/// @brief Return whether the image is usable.
		[[nodiscard]]
		explicit operator bool() const noexcept;

	private:
		std::span<std::byte> pixels_;
		ImageView view_;
	};

}  // namespace ladybyte::image
