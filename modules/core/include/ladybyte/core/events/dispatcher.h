/// @file
/// @brief Synchronous event dispatch on a single consumer thread.
#pragma once

#include <ladybyte/core/events/detail/callback_list.h>

#include <functional>
#include <optional>
#include <type_traits>

namespace ladybyte::core::events {
	class DispatchContext {
		bool handled_{}, stopped_{}, prevented_{};
		bool cancellable;

	public:
		explicit DispatchContext(bool cancellable = true) noexcept
		    : cancellable(cancellable) {}

		void markHandled() noexcept {
			handled_ = true;
		}

		[[nodiscard]] bool handled() const noexcept {
			return handled_;
		}

		void stopPropagation() noexcept {
			stopped_ = true;
		}

		[[nodiscard]] bool stopped() const noexcept {
			return stopped_;
		}

		bool preventDefault() noexcept {
			return prevented_ = cancellable;
		}

		[[nodiscard]] bool prevented() const noexcept {
			return prevented_;
		}
	};

	template <typename EventType>
	class Dispatcher final {
	public:
		using Handler = std::function<void(const EventType&, DispatchContext&)>;

		struct Options {
			/// @brief Lower values run first, with ties in registration order.
			int priority{};
			std::function<bool(const EventType&)> filter;
		};

		template <typename T, typename F>
		[[nodiscard]] Subscription subscribe(F&& callback, Options options = {}) {
			return subscribeAll(
			    [fn = std::forward<F>(callback)](const EventType& event,
				                                 DispatchContext& context) mutable {
				    auto invoke = [&](const T& value) {
					    if constexpr (std::is_invocable_v<F&, const T&, DispatchContext&>) {
						    std::invoke(fn, value, context);
					    } else {
						    std::invoke(fn, value);
					    }
				    };
				    if constexpr (std::is_same_v<T, EventType>) {
					    invoke(event);
				    } else if (auto payload = event.template get<T>()) {
					    invoke(*payload);
				    }
			    },
			    std::move(options));
		}

		[[nodiscard]] Subscription subscribeAll(Handler callback, Options options = {}) {
			if (closed || !callback) {
				return {};
			}
			if (!options.filter) {
				return callbacks.add(std::move(callback), options.priority);
			}
			return callbacks.add(
			    [filter = std::move(options.filter),
				 fn = std::move(callback)](const EventType& event, DispatchContext& context) {
				    if (filter(event)) {
					    fn(event, context);
				    }
			    },
			    options.priority);
		}

		/// @brief Dispatch once. Closed or recursive dispatch returns a fresh
		/// context.
		DispatchContext dispatch(const EventType& event) {
			return tryDispatch(event).value_or(DispatchContext{});
		}

		/// @brief Dispatch with an owner-supplied cancellation decision.
		/// @return Empty if dispatch is recursive or the dispatcher is closed.
		std::optional<DispatchContext> tryDispatch(const EventType& event,
		                                           bool cancellable = true) {
			if (closed || busy) {
				return {};
			}
			busy = true;

			struct Guard {
				bool& busy;

				~Guard() {
					busy = false;
				}
			} guard{busy};

			DispatchContext context(cancellable);
			callbacks.visit([&](const Handler& handler) {
				handler(event, context);
				return !context.stopped();
			});
			return context;
		}

		void clear() {
			callbacks.clear();
		}

		void shutdown() {
			closed = true;
			clear();
		}

	private:
		detail::CallbackList<Handler> callbacks;
		bool busy{}, closed{};
	};
}  // namespace ladybyte::core::events
