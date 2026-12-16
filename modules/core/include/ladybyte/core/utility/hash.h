/// @file
/// @brief Stable, non-cryptographic 64-bit hashes.
#pragma once

#include <ladybyte/core/types.h>

#include <initializer_list>
#include <string_view>

namespace ladybyte::core {
	namespace detail {
		inline constexpr u64 FnvOffset = 14695981039346656037ull;
		inline constexpr u64 FnvPrime = 1099511628211ull;

		constexpr u64 hashOctet(u64 hash, unsigned octet) noexcept {
			return (hash ^ octet) * FnvPrime;
		}
	}  // namespace detail

	/// @brief FNV-1a over the input bytes, stable across platforms and
	/// releases.
	[[nodiscard]] constexpr u64 hashBytes(ByteView bytes) noexcept {
		u64 hash = detail::FnvOffset;
		for (Byte byte : bytes) {
			hash = detail::hashOctet(hash, std::to_integer<unsigned>(byte));
		}
		return hash;
	}

	/// @brief FNV-1a over the supplied string bytes, including embedded nulls.
	[[nodiscard]] constexpr u64 hashString(std::string_view text) noexcept {
		u64 hash = detail::FnvOffset;
		for (unsigned char byte : text) {
			hash = detail::hashOctet(hash, byte);
		}
		return hash;
	}

	/// @brief FNV-1a over first and second encoded as consecutive little-endian
	/// octets.
	[[nodiscard]] constexpr u64 hashCombine(u64 first, u64 second) noexcept {
		u64 hash = detail::FnvOffset;
		for (u64 word : {first, second}) {
			for (unsigned shift = 0; shift < 64; shift += 8) {
				hash = detail::hashOctet(hash, static_cast<unsigned>((word >> shift) & 0xff));
			}
		}
		return hash;
	}
}  // namespace ladybyte::core
