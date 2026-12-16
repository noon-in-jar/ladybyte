#include <ladybyte/core/memory/allocator.h>

namespace ladybyte::core::memory {
	void*
	Allocator::resize(void* p, Size oldSize, Size bytes, Size alignment, Source source) noexcept {
		if (!bytes) {
			if (p) {
				release(p, oldSize, alignment);
			}
			return nullptr;
		}
		if (p && capabilities().order == Order::Lifo) {
			return nullptr;
		}
		auto next = tryAllocate(bytes, alignment, source);
		if (next && p) {
			memcpy(next, p, std::min(oldSize, bytes));
			if (!release(p, oldSize, alignment)) {
				release(next, bytes, alignment);
				return nullptr;
			}
		}
		return next;
	}

	void* System::tryAllocate(Size n, Size a, Source) noexcept {
		std::lock_guard lock(mutex);
		if (validAlignment(a) && a <= SIZE_MAX / 2 && checkedAdd(n, a) &&
		    checkedAdd(usage.current, n)) {
			try {
				auto p = std::pmr::new_delete_resource()->allocate(std::max(n, Size{1}), a);
				usage.add(n);
				usage.reserved = usage.committed = usage.current;
				return p;
			} catch (const std::bad_alloc&) {
			}
		}
		++usage.failed;
		return nullptr;
	}

	bool System::release(void* p, Size n, Size a) noexcept {
		if (!p) {
			return true;
		}
		std::lock_guard lock(mutex);
		std::pmr::new_delete_resource()->deallocate(p, std::max(n, Size{1}), a);
		usage.remove(n);
		usage.reserved = usage.committed = usage.current;
		return true;
	}
}  // namespace ladybyte::core::memory
