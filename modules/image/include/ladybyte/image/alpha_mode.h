/// @file
#pragma once

#include <cstdint>
#include <ladybyte/image/export.h>
#include <string_view>

namespace ladybyte::image {

	/// @brief Relationship between color samples and alpha.
	enum class AlphaMode : std::uint8_t { None = 0, Straight, Premultiplied };

	/// @brief Return the display name for the value.
	[[nodiscard]]
	LADYBYTE_IMAGE_API std::string_view to_string(AlphaMode mode) noexcept;

} // namespace ladybyte::image
