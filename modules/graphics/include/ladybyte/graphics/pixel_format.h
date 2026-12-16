/// @file
#pragma once

#include <cstdint>
#include <string_view>

namespace ladybyte::graphics {

	/// @brief Interleaved component storage and ordering.
	enum class PixelFormat : std::uint8_t {
		Unknown = 0,

		// 8-bit unsigned normalized.
		R8,
		RG8,
		RGB8,
		RGBA8,
		BGR8,
		BGRA8,

		// 16-bit unsigned normalized.
		R16,
		RG16,
		RGB16,
		RGBA16,

		// 32-bit floating point.
		R32F,
		RG32F,
		RGB32F,
		RGBA32F,

		/// @brief 8-bit unsigned normalized alpha, red, green, blue bytes.
		ARGB8
	};

	/// @brief Storage requirements for a single pixel.
	struct PixelFormatInfo {
		/// @brief Described component layout.
		PixelFormat format = PixelFormat::Unknown;

		/// @brief Stored components per pixel.
		std::uint8_t channels = 0;
		/// @brief Byte width of one component.
		std::uint8_t bytes_per_channel = 0;
		/// @brief Byte width of one pixel.
		std::uint8_t bytes_per_pixel = 0;

		/// @brief Whether the components are floating-point values.
		bool floating_point = false;
		/// @brief Whether integers represent normalized samples.
		bool normalized = false;
	};

	/// @brief Describe the component layout, or return an empty description for
	/// an invalid format.
	[[nodiscard]] PixelFormatInfo pixel_format_info(PixelFormat format) noexcept;

	/// @brief Return the number of stored components per pixel.
	[[nodiscard]] std::uint32_t channel_count(PixelFormat format) noexcept;

	/// @brief Return the byte width of a component.
	[[nodiscard]] std::uint32_t bytes_per_channel(PixelFormat format) noexcept;

	/// @brief Return the byte width of a pixel.
	[[nodiscard]] std::uint32_t bytes_per_pixel(PixelFormat format) noexcept;

	/// @brief Return the bit width of a pixel.
	[[nodiscard]] std::uint32_t bits_per_pixel(PixelFormat format) noexcept;

	/// @brief Return whether components use floating-point storage.
	[[nodiscard]] bool is_floating_point(PixelFormat format) noexcept;

	/// @brief Return whether components use normalized integer storage.
	[[nodiscard]] bool is_normalized(PixelFormat format) noexcept;

	/// @brief Return whether the representation is usable.
	[[nodiscard]] bool is_valid(PixelFormat format) noexcept;

	/// @brief Return the display name for the value.
	[[nodiscard]] std::string_view to_string(PixelFormat format) noexcept;

	/// @brief Relationship between color samples and alpha.
	enum class AlphaMode : std::uint8_t {
		NoAlpha = 0,
		Straight,
		Premultiplied
	};

	/// @brief Return the display name for the value.
	[[nodiscard]] std::string_view to_string(AlphaMode mode) noexcept;

	/// @brief Transfer function associated with color samples.
	enum class ColorSpace : std::uint8_t {
		Unknown = 0,
		SRGB,
		LinearSRGB
	};

	/// @brief Return the display name for the value.
	[[nodiscard]] std::string_view to_string(ColorSpace space) noexcept;

}  // namespace ladybyte::graphics
