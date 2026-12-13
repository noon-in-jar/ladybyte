/// @file
/// @brief Move-only lifetime handle for an event callback.
#pragma once

#include <atomic>
#include <memory>
#include <utility>

namespace ladybyte::core::events {
	namespace detail {
		template<typename Callback>
		class CallbackList;
	}

	class Subscription {
		template<typename Callback>
		friend class detail::CallbackList;

		std::shared_ptr<std::atomic_bool> connected;

	  public:
		Subscription()						   = default;
		Subscription(Subscription &&) noexcept = default;

		Subscription &operator=(Subscription &&other) noexcept {
			if (this != &other) {
				reset();
				connected = std::move(other.connected);
			}
			return *this;
		}

		~Subscription() {
			reset();
		}

		void reset() noexcept {
			if (connected)
				connected->store(false);
			connected.reset();
		}

		[[nodiscard]] bool active() const noexcept {
			return connected && connected->load();
		}
	};
} // namespace ladybyte::core::events
