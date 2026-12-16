/// @file
/// @brief Direct, synchronous callbacks with scoped connections.
#pragma once

#include <ladybyte/core/events/detail/callback_list.h>

#include <functional>
#include <type_traits>

namespace ladybyte::core::events {
	/// @brief A signal owned and emitted by a single thread.
	/// @details Value arguments are copied for each listener. Use references
	/// for shared arguments. A connection added during emission joins the next
	/// emit.
	template <typename... Args>
	class Signal {
		using Handler = std::function<void(Args...)>;
		detail::CallbackList<Handler> callbacks;

	public:
		template <typename F>
		[[nodiscard]] Subscription connect(F&& callback) {
			Handler handler(std::forward<F>(callback));
			if (!handler) {
				return {};
			}
			return callbacks.add(std::move(handler));
		}

		void emit(Args... args) {
			callbacks.visit([&](const Handler& handler) {
				handler(
				    static_cast<std::conditional_t<std::is_rvalue_reference_v<Args>, Args, Args&>>(
				        args)...);
				return true;
			});
		}

		void disconnectAll() {
			callbacks.clear();
		}

		[[nodiscard]] bool empty() const noexcept {
			return callbacks.empty();
		}
	};
}  // namespace ladybyte::core::events
