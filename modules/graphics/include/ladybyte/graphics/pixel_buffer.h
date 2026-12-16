/// @file
#pragma once

#include <ladybyte/graphics/pixel_format.h>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <type_traits>

namespace ladybyte::graphics {
	/// @brief Corner at the left edge of the first stored row.
	enum class Origin : std::uint8_t {
		TopLeft = 0,
		BottomLeft
	};

	/// @brief Layout of a borrowed interleaved pixel buffer.
	struct PixelLayout {
		std::uint32_t width{};
		std::uint32_t height{};
		std::size_t stride{};
		PixelFormat format{};
		ColorSpace color_space{};
		AlphaMode alpha_mode{};
		Origin origin{};

		[[nodiscard]] std::uint64_t row_size_bytes() const noexcept {
			return std::uint64_t{width} * bytes_per_pixel(format);
		}
	};

	enum class PixelBufferError {
		Valid,
		InvalidLayout,
		InvalidStride,
		Overflow,
		TooSmall,
		Misaligned
	};

	/// @brief Borrowed pixels. The caller keeps the backing storage alive and
	/// stationary. Rows are indexed in storage order, with x increasing right.
	template <class Byte>
	    requires std::is_same_v<std::remove_const_t<Byte>, std::byte>
	struct BasicPixelBuffer {
		PixelLayout layout;
		std::span<Byte> bytes;

		[[nodiscard]] PixelBufferError validate() const noexcept {
			const auto alignment = bytes_per_channel(layout.format);
			if (!layout.width || !layout.height || !alignment ||
			    layout.origin > Origin::BottomLeft ||
			    layout.alpha_mode > AlphaMode::Premultiplied ||
			    layout.color_space > ColorSpace::LinearSRGB) {
				return PixelBufferError::InvalidLayout;
			}

			const auto row = layout.row_size_bytes();
			constexpr auto maximum = std::numeric_limits<std::size_t>::max();
			if (row > maximum) {
				return PixelBufferError::Overflow;
			}
			if (layout.stride < row || layout.stride % alignment) {
				return PixelBufferError::InvalidStride;
			}
			const auto preceding = layout.height - 1;
			if (preceding > (maximum - row) / layout.stride) {
				return PixelBufferError::Overflow;
			}
			if (bytes.size() < preceding * layout.stride + row) {
				return PixelBufferError::TooSmall;
			}
			if (reinterpret_cast<std::uintptr_t>(bytes.data()) % alignment) {
				return PixelBufferError::Misaligned;
			}
			return PixelBufferError::Valid;
		}

		/// @brief Active bytes in a stored row, excluding padding.
		[[nodiscard]] std::span<Byte> row(std::uint32_t y) const noexcept {
			if (y >= layout.height || validate() != PixelBufferError::Valid) {
				return {};
			}
			return bytes.subspan(y * layout.stride,
			                     static_cast<std::size_t>(layout.row_size_bytes()));
		}
	};

	using PixelBuffer = BasicPixelBuffer<const std::byte>;
	using MutablePixelBuffer = BasicPixelBuffer<std::byte>;

	/// @brief Pack straight RGBA8 components into a native 0xAARRGGBB word.
	[[nodiscard]] constexpr std::uint32_t
	premultiply_argb32(std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a) noexcept {
		const auto multiply = [a](std::uint32_t value) {
			return (value * a + 127) / 255;
		};
		return (std::uint32_t{a} << 24) | (multiply(r) << 16) | (multiply(g) << 8) | multiply(b);
	}
}  // namespace ladybyte::graphics
