/// @file
/// @brief UUIDs for persistent identifiers.
#pragma once

#include <array>
#include <compare>
#include <ladybyte/core/export.h>
#include <ladybyte/core/result.h>
#include <ladybyte/core/types.h>
#include <string>
#include <string_view>

namespace ladybyte::core {
	class LADYBYTE_CORE_API Uuid {
		std::array<Byte, 16> value{};

	  public:
		[[nodiscard]] static Uuid nil() noexcept;
		/// @brief Generate a random version 4 UUID.
		[[nodiscard]] static Result<Uuid> generate();

		/// @brief Parse hyphenated hexadecimal text in either case.
		[[nodiscard]] static Result<Uuid> parse(std::string_view text);
		/// @brief Format as lowercase 8-4-4-4-12 hexadecimal text.
		[[nodiscard]] std::string		   toString() const;
		[[nodiscard]] std::array<Byte, 16> bytes() const noexcept;
		[[nodiscard]] bool				   isNil() const noexcept;

		auto operator<=>(const Uuid &) const = default;
	};
} // namespace ladybyte::core
