#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>

namespace ladybyte::image::detail {
	inline float read_component(std::span<const std::byte> bytes,
								std::size_t size, unsigned index) {
		const auto *value = bytes.data() + size * index;
		if (size == 4) {
			float result;
			std::memcpy(&result, value, sizeof(result));
			return result;
		}
		if (size == 2) {
			std::uint16_t result;
			std::memcpy(&result, value, sizeof(result));
			return result / 65535.0f;
		}
		return std::to_integer<unsigned>(*value) / 255.0f;
	}

	inline void write_component(std::span<std::byte> bytes, std::size_t size,
								unsigned index, float value) {
		auto *out = bytes.data() + size * index;
		if (size == 4) {
			std::memcpy(out, &value, sizeof(value));
			return;
		}
		const auto normalized =
			std::isnan(value) ? 0.0f : std::clamp(value, 0.0f, 1.0f);
		if (size == 2) {
			const auto result =
				static_cast<std::uint16_t>(std::lround(normalized * 65535.0f));
			std::memcpy(out, &result, sizeof(result));
		} else {
			*out = static_cast<std::byte>(std::lround(normalized * 255.0f));
		}
	}
} // namespace ladybyte::image::detail
