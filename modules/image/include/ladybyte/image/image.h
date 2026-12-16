/// @file
#pragma once

#include <ladybyte/image/export.h>
#include <ladybyte/image/image_view.h>

#include <memory>
#include <memory_resource>

namespace ladybyte::image {

	/// @brief Options for allocating pixel storage.
	struct ImageCreateOptions {
		/// @brief Power-of-two alignment in bytes for the address and stride of
		/// each row.
		std::size_t row_alignment = 1;

		/// @brief Initialize all allocated bytes to zero when true.
		bool zero_initialize = true;
	};

	/// @brief Move-only owner of pixel storage and its metadata. Moving leaves
	/// the source empty.
	class LADYBYTE_IMAGE_API Image {
	public:
		/// @brief Construct an empty image.
		Image() noexcept = default;
		/// @brief Release owned pixel storage.
		~Image();

		// Explicit ownership semantics.

		/// @brief Copy construction is disabled. See clone().
		Image(const Image&) = delete;
		/// @brief Copy assignment is disabled. See copy_from().
		Image& operator=(const Image&) = delete;

		/// @brief Transfer pixel storage and leave the source empty.
		Image(Image&& other) noexcept;
		/// @brief Replace owned storage and leave the source empty.
		Image& operator=(Image&& other) noexcept;

		// Creation.

		/// @brief Allocate pixel storage with explicit metadata.
		/// @note Uses the current default PMR resource, which must outlive the
		/// image.
		[[nodiscard]]
		static core::Result<Image, ImageError> create(const ImageInfo& info,
		                                              const ImageCreateOptions& options = {});

		/// @brief Allocate pixel storage and infer the channel model from the
		/// format.
		[[nodiscard]]
		static core::Result<Image, ImageError> create(std::uint32_t width,
		                                              std::uint32_t height,
		                                              PixelFormat format,
		                                              const ImageCreateOptions& options = {});

		/// @brief Copy the source pixels into independently owned storage.
		[[nodiscard]]
		static core::Result<Image, ImageError> copy_from(ImageView source,
		                                                 const ImageCreateOptions& options = {});

		/// @brief Copy pixels and metadata into independently owned storage.
		[[nodiscard]]
		core::Result<Image, ImageError> clone() const;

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

		/// @brief Return the number of components per pixel.
		[[nodiscard]]
		std::uint32_t channels() const noexcept;

		/// @brief Return the byte width of a pixel.
		[[nodiscard]]
		std::uint32_t bytes_per_pixel() const noexcept;

		/// @brief Return whether the channel model includes alpha.
		[[nodiscard]]
		bool has_alpha() const noexcept;

		// Memory access.

		/// @brief Borrow a pointer to the start of pixel storage.
		[[nodiscard]]
		std::byte* data() noexcept;

		/// @brief Borrow a pointer to the start of pixel storage.
		[[nodiscard]]
		const std::byte* data() const noexcept;

		/// @brief Borrow the storage span, including any padding in the span.
		[[nodiscard]]
		std::span<std::byte> pixels() noexcept;

		/// @brief Borrow the storage span, including any padding in the span.
		[[nodiscard]]
		std::span<const std::byte> pixels() const noexcept;

		/// @brief Borrow just the pixel bytes of a stored row. An invalid index
		/// returns an empty span.
		[[nodiscard]]
		std::span<std::byte> row(std::uint32_t y);

		/// @brief Borrow just the pixel bytes of a stored row. An invalid index
		/// returns an empty span.
		[[nodiscard]]
		std::span<const std::byte> row(std::uint32_t y) const;

		/// @brief Borrow one pixel in stored coordinates. An invalid coordinate
		/// returns an empty span.
		[[nodiscard]]
		std::span<std::byte> pixel(std::uint32_t x, std::uint32_t y);

		/// @brief Borrow one pixel in stored coordinates. An invalid coordinate
		/// returns an empty span.
		[[nodiscard]]
		std::span<const std::byte> pixel(std::uint32_t x, std::uint32_t y) const;

		// Views.

		/// @brief Borrow a view valid while the underlying storage remains
		/// alive and stationary.
		[[nodiscard]]
		MutableImageView view() noexcept;

		/// @brief Borrow a view valid while the underlying storage remains
		/// alive and stationary.
		[[nodiscard]]
		ImageView view() const noexcept;

		/// @brief Borrow a read-only view of the pixels.
		[[nodiscard]]
		ImageView const_view() const noexcept;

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

		// Lifetime management.

		void reset() noexcept;

		void swap(Image& other) noexcept;

	private:
		friend core::Result<void, ImageError> convert_origin(Image&, ImageOrigin);
		friend core::Result<void, ImageError> premultiply_alpha(Image&);
		friend core::Result<void, ImageError> unpremultiply_alpha(Image&);

		ImageInfo info_;
		std::size_t stride_{};

		struct StorageDeleter {
			std::pmr::memory_resource* resource{};
			std::size_t size{};
			std::size_t alignment{};
			void operator()(std::byte* pointer) const noexcept;
		};

		std::unique_ptr<std::byte[], StorageDeleter> buffer_{nullptr, StorageDeleter{}};
	};

}  // namespace ladybyte::image
