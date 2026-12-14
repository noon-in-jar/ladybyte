/// @file
#pragma once

#include <cstdint>
#include <ladybyte/image/export.h>
#include <string_view>

namespace ladybyte::image {

	/// @brief Transfer function associated with color samples.
	enum class ColorSpace : std::uint8_t { Unknown = 0, SRGB, LinearSRGB };

	/// @brief Return the display name for the value.
	[[nodiscard]]
	LADYBYTE_IMAGE_API std::string_view to_string(ColorSpace space) noexcept;

} // namespace ladybyte::image
