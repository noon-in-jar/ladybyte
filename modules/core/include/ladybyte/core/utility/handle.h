/// @file
/// @brief Table-local, generation-checked handles.
#pragma once

#include <ladybyte/core/types.h>

#include <compare>
#include <limits>
#include <memory_resource>
#include <stdexcept>
#include <utility>
#include <vector>

namespace ladybyte::core {
	template <typename T>
	struct Handle {
		u32 index{};
		u32 generation{};

		/// @brief Report whether this is non-null. Use contains() to check
		/// liveness.
		[[nodiscard]] constexpr bool valid() const noexcept {
			return generation != 0;
		}

		auto operator<=>(const Handle&) const = default;
	};

	/// @brief Own resources at stable addresses until erasure.
	/// @details Handles are local to this table. Synchronize concurrent access
	/// externally. The memory resource must outlive the table.
	template <typename T>
	class HandleMap {
		static constexpr u32 NoSlot = std::numeric_limits<u32>::max();

		struct Slot {
			T* value{};
			u32 generation{1};
			u32 next{NoSlot};
		};

		std::pmr::vector<Slot> slots;
		u32 freeSlot{NoSlot};
		Size count{};

	public:
		using Handle = core::Handle<T>;

		explicit HandleMap(std::pmr::memory_resource* resource)
		    : slots(resource) {}

		HandleMap(const HandleMap&) = delete;
		HandleMap& operator=(const HandleMap&) = delete;

		~HandleMap() {
			clear();
		}

		template <typename... Args>
		Handle create(Args&&... args) {
			const bool append = freeSlot == NoSlot;
			u32 index = freeSlot;
			if (append) {
				if (slots.size() == NoSlot) {
					throw std::length_error("HandleMap slot limit reached");
				}
				index = static_cast<u32>(slots.size());
				slots.emplace_back();
			}

			auto& slot = slots[index];
			std::pmr::polymorphic_allocator<T> allocator(slots.get_allocator().resource());
			try {
				slot.value = allocator.template new_object<T>(std::forward<Args>(args)...);
			} catch (...) {
				if (append) {
					slots.pop_back();
				}
				throw;
			}

			freeSlot = slot.next;
			++count;
			return {index, slot.generation};
		}

		[[nodiscard]] T* get(Handle handle) noexcept {
			return const_cast<T*>(std::as_const(*this).get(handle));
		}

		[[nodiscard]] const T* get(Handle handle) const noexcept {
			if (!handle.valid() || handle.index >= slots.size()) {
				return nullptr;
			}

			const auto& slot = slots[handle.index];
			return slot.generation == handle.generation ? slot.value : nullptr;
		}

		[[nodiscard]] bool contains(Handle handle) const noexcept {
			return get(handle) != nullptr;
		}

		bool erase(Handle handle) {
			if (!contains(handle)) {
				return false;
			}

			auto& slot = slots[handle.index];
			auto* value = std::exchange(slot.value, nullptr);
			--count;
			// A wrapped generation retires the slot permanently.
			if (++slot.generation != 0) {
				slot.next = freeSlot;
				freeSlot = handle.index;
			}
			std::pmr::polymorphic_allocator<T>(slots.get_allocator().resource())
			    .delete_object(value);
			return true;
		}

		/// @brief Destroy all values while preserving stale-handle
		/// invalidation.
		void clear() {
			for (Size index = 0; index < slots.size(); ++index) {
				if (slots[index].value) {
					erase({static_cast<u32>(index), slots[index].generation});
				}
			}
		}

		[[nodiscard]] Size size() const noexcept {
			return count;
		}
	};
}  // namespace ladybyte::core
