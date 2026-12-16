/// @file
/// @brief An event envelope independent of its payload and routing metadata.
#pragma once

#include <ladybyte/core/time/clock.h>
#include <ladybyte/core/types.h>

#include <memory>
#include <type_traits>
#include <variant>

namespace ladybyte::core::events {
	struct EventMetadata {
		time::TimePoint timestamp{};
		u64 sequence{};
	};

	namespace detail {
		template <typename T>
		inline constexpr bool isVariant = false;

		template <typename... Types>
		inline constexpr bool isVariant<std::variant<Types...>> = true;

		template <typename T, typename... Types>
		const T* getPayload(const std::variant<Types...>& payload) noexcept {
			if constexpr (((std::is_same_v<T, Types> ? 1 : 0) + ...) == 1) {
				return std::get_if<T>(&payload);
			}
			return nullptr;
		}
	}  // namespace detail

	template <typename Payload, typename Metadata = EventMetadata>
	struct Event {
		Payload payload;
		Metadata metadata{};

		template <typename T>
		[[nodiscard]] const T* get() const noexcept {
			if constexpr (std::is_same_v<T, Payload>) {
				return std::addressof(payload);
			} else if constexpr (detail::isVariant<Payload>) {
				return detail::getPayload<T>(payload);
			} else {
				return nullptr;
			}
		}

		template <typename T>
		[[nodiscard]] bool is() const noexcept {
			return get<T>() != nullptr;
		}
	};
}  // namespace ladybyte::core::events
