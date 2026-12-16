/// @file
/// @brief Byte operations, checked sizes and binary units.
#pragma once
#include <ladybyte/core/types.h>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <optional>

/// @brief Raw storage, object ownership and memory diagnostics for Core.
namespace ladybyte::core::memory {
	/// @brief Unsigned byte count or alignment in bytes.
	using Size = core::Size;
	/// @brief Default alignment for ordinary scalar types.
	inline constexpr Size DefaultAlignment = alignof(std::max_align_t);
	/// @brief Compare two readable byte ranges lexicographically.
	using std::memcmp;
	/// @brief Copy bytes between nonoverlapping ranges.
	using std::memcpy;
	/// @brief Copy bytes between possibly overlapping ranges.
	using std::memmove;
	/// @brief Fill a writable range with a repeated byte.
	using std::memset;

	/// @brief Clear a writable byte range.
	/// @param[out] p Destination, nullable only when n is zero.
	/// @param[in] n Number of bytes to clear.
	inline void zero(void* p, Size n) {
		if (n) {
			memset(p, 0, n);
		}
	}

	/// @brief Clear a range using volatile writes to prevent dead-store
	/// removal.
	/// @param[out] p Destination, nullable only when n is zero.
	/// @param[in] n Number of bytes to clear.
	inline void secureZero(void* p, Size n) noexcept {
		auto bytes = static_cast<volatile unsigned char*>(p);
		while (n--) {
			*bytes++ = 0;
		}
	}

	/// @brief Validate a requested alignment.
	/// @param[in] a Alignment in bytes.
	/// @return True for nonzero powers of two.
	constexpr bool validAlignment(Size a) {
		return std::has_single_bit(a);
	}

	/// @brief Compute a size sum without unsigned wraparound.
	/// @param[in] a First operand.
	/// @param[in] b Second operand.
	/// @return The sum, or an empty optional on overflow.
	constexpr std::optional<Size> checkedAdd(Size a, Size b) {
		if (a > SIZE_MAX - b) {
			return {};
		}
		return a + b;
	}

	/// @brief Compute a size product without unsigned wraparound.
	/// @param[in] a First operand.
	/// @param[in] b Second operand.
	/// @return The product, or an empty optional on overflow.
	constexpr std::optional<Size> checkedMultiply(Size a, Size b) {
		if (a && b > SIZE_MAX / a) {
			return {};
		}
		return a * b;
	}

	/// @brief Round a byte count up to a multiple of the alignment.
	/// @param[in] n Byte count to round.
	/// @param[in] a Power-of-two alignment in bytes.
	/// @return Rounded size, or an empty optional on invalid alignment or
	/// overflow.
	constexpr std::optional<Size> alignUp(Size n, Size a) {
		if (!validAlignment(a) || !checkedAdd(n, a - 1)) {
			return {};
		}
		return (n + a - 1) & ~(a - 1);
	}

	/// @brief Test an address without dereferencing it.
	/// @param[in] p Address to inspect, including null.
	/// @param[in] a Requested alignment in bytes.
	/// @return True if the alignment is valid and divides the numeric address.
	inline bool aligned(const void* p, Size a) {
		return validAlignment(a) && !(reinterpret_cast<std::uintptr_t>(p) & (a - 1));
	}

	/// @brief Bytes in one kibibyte.
	inline constexpr Size KiB = 1024;
	/// @brief Bytes in one mebibyte.
	inline constexpr Size MiB = 1024 * KiB;
	/// @brief Bytes in one gibibyte.
	inline constexpr Size GiB = 1024 * MiB;

	/// @brief Compile-time binary size literals. Oversized results fail
	/// compilation.
	namespace literals {
		/// @brief Convert a count of binary units to bytes at compile time.
		/// @param[in] n Unit count.
		/// @param[in] unit Nonzero bytes per unit.
		/// @return The representable byte count. Overflow prevents constant
		/// evaluation.
		consteval Size units(unsigned long long n, Size unit) {
			if (n > SIZE_MAX / unit) {
				throw "size overflow";
			}
			return n * unit;
		}

		/// @brief Convert a kibibyte literal to bytes.
		/// @param[in] n Number of kibibytes.
		/// @return The byte count, checked at compile time.
		consteval Size operator""_KiB(unsigned long long n) {
			return units(n, KiB);
		}

		/// @brief Convert a mebibyte literal to bytes.
		/// @param[in] n Number of mebibytes.
		/// @return The byte count, checked at compile time.
		consteval Size operator""_MiB(unsigned long long n) {
			return units(n, MiB);
		}

		/// @brief Convert a gibibyte literal to bytes.
		/// @param[in] n Number of gibibytes.
		/// @return The byte count, checked at compile time.
		consteval Size operator""_GiB(unsigned long long n) {
			return units(n, GiB);
		}
	}  // namespace literals
}  // namespace ladybyte::core::memory
