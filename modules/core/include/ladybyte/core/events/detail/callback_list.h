#pragma once

#include <ladybyte/core/events/subscription.h>

#include <algorithm>
#include <vector>

namespace ladybyte::core::events::detail {
	template <typename Callback>
	class CallbackList {
		struct Slot {
			Callback callback;
			std::shared_ptr<std::atomic_bool> connected;
			int priority;
		};

		using Slots = std::vector<std::shared_ptr<Slot>>;
		std::shared_ptr<Slots> slots;

	public:
		CallbackList() = default;
		CallbackList(const CallbackList&) = delete;
		CallbackList& operator=(const CallbackList&) = delete;

		~CallbackList() {
			clear();
		}

		Subscription add(Callback callback, int priority = 0) {
			if (!slots) {
				slots = std::make_shared<Slots>();
			} else if (slots.use_count() > 1) {
				slots = std::make_shared<Slots>(*slots);
			}
			std::erase_if(*slots, [](const auto& slot) {
				return !slot->connected->load();
			});

			Subscription subscription;
			subscription.connected = std::make_shared<std::atomic_bool>(true);
			auto position = std::upper_bound(
			    slots->begin(), slots->end(), priority, [](int value, const auto& slot) {
				    return value < slot->priority;
			    });
			slots->insert(position,
			              std::make_shared<Slot>(
			                  Slot{std::move(callback), subscription.connected, priority}));
			return subscription;
		}

		/// @brief A callback returning false ends traversal.
		template <typename F>
		void visit(F&& invoke) {
			auto snapshot = slots;
			if (!snapshot) {
				return;
			}
			for (const auto& slot : *snapshot) {
				if (slot->connected->load() && !invoke(slot->callback)) {
					break;
				}
			}
		}

		void clear() noexcept {
			auto snapshot = std::move(slots);
			if (snapshot) {
				for (const auto& slot : *snapshot) {
					slot->connected->store(false);
				}
			}
		}

		[[nodiscard]] bool empty() const noexcept {
			return !slots || std::none_of(slots->begin(), slots->end(), [](const auto& slot) {
				return slot->connected->load();
			});
		}
	};
}  // namespace ladybyte::core::events::detail
