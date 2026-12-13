/// @file
/// @brief Common scalar and borrowed byte range types.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace ladybyte::core {
	using i8  = std::int8_t;
	using i16 = std::int16_t;
	using i32 = std::int32_t;
	using i64 = std::int64_t;

	using u8  = std::uint8_t;
	using u16 = std::uint16_t;
	using u32 = std::uint32_t;
	using u64 = std::uint64_t;

	using f32 = float;
	using f64 = double;

	/// @brief Unsigned size or count.
	using Size = std::size_t;
	/// @brief Raw byte.
	using Byte = std::byte;

	/// @brief Borrowed read-only byte range.
	using ByteView = std::span<const Byte>;
	/// @brief Borrowed writable byte range.
	using MutableByteView = std::span<Byte>;
} // namespace ladybyte::core
