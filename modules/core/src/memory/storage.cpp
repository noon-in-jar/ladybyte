#include "sanitizer.h"

#include <ladybyte/core/memory/storage.h>
#include <ladybyte/core/types.h>

#include <memory>
#include <stdexcept>

namespace ladybyte::core::memory {
	namespace {
#if __has_feature(address_sanitizer) || defined(__SANITIZE_ADDRESS__) ||                           \
    defined(LADYBYTE_VALGRIND) || __has_feature(memory_sanitizer)
		constexpr Size guard = 16;
#else
		constexpr Size guard = 0;
#endif
		Size require(std::optional<Size> n) {
			if (!n || !*n) {
				throw std::bad_alloc();
			}
			return *n;
		}

		Allocator& check(Allocator& parent) {
			if (parent.capabilities().order != Order::Arbitrary) {
				throw std::invalid_argument("Storage needs an arbitrary-order upstream");
			}
			return parent;
		}
	}  // namespace

	struct Arena::Record {
		Record* previous;
		Size start, size, alignment;
		void* pointer;
	};

	Arena::Arena(Allocator& parent, Size bytes, bool stack)
	    : upstream(check(parent)),
	      storage(static_cast<Byte*>(parent.allocate(require(bytes), DefaultAlignment))),
	      capacity(bytes),
	      lifo(stack) {
		usage.reserved = usage.committed = bytes;
		invalidate(storage, capacity);
	}

	Arena::~Arena() {
		reset();
		expose(storage, capacity);
		upstream.deallocate(storage, capacity, DefaultAlignment);
	}

	void* Arena::tryAllocate(Size n, Size a, Source source) noexcept {
		auto fail = [this]() -> void* {
			++usage.failed;
			return nullptr;
		};
		if (!validAlignment(a) || a > SIZE_MAX / 2 ||
		    capacity - used < sizeof(Record) + 2 * guard) {
			return fail();
		}
		auto size = std::max(n, Size{1});
		auto start = storage + used;
		void* payload = start + sizeof(Record) + guard;
		Size space = capacity - used - sizeof(Record) - 2 * guard;
		if (size > space || !std::align(std::max(a, DefaultAlignment), size, payload, space)) {
			return fail();
		}
		auto end =
		    alignUp(Size(static_cast<Byte*>(payload) - storage) + size + guard, DefaultAlignment);
		if (!end || *end > capacity) {
			return fail();
		}
#ifdef LADYBYTE_SYSTEM_BACKED
		payload = upstream.tryAllocate(n, a, source);
		if (!payload) {
			return fail();
		}
#else
		fresh(payload, n);
#endif
		expose(start, sizeof(Record));
		last = ::new (start) Record{last, used, n, a, payload};
		used = *end;
		usage.add(n);
		usage.metadata += sizeof(Record);
		usage.unused = used - usage.metadata - usage.current;
		return payload;
	}

	void Arena::pop() noexcept {
		auto record = *last;
#ifdef LADYBYTE_SYSTEM_BACKED
		upstream.release(record.pointer, record.size, record.alignment);
#endif
		invalidate(storage + record.start, used - record.start);
		last = record.previous;
		used = record.start;
		usage.remove(record.size);
		usage.metadata -= sizeof(Record);
		usage.unused = used - usage.metadata - usage.current;
	}

	bool Arena::release(void* p, Size n, Size a) noexcept {
		if (!p) {
			return true;
		}
		if (lifo) {
			if (!last || last->pointer != p || last->size != n || last->alignment != a) {
				return false;
			}
			pop();
			return true;
		}
		for (auto r = last; r; r = r->previous) {
			if (r->pointer != p) {
				continue;
			}
			if (r->size != n || r->alignment != a) {
				return false;
			}
#ifdef LADYBYTE_SYSTEM_BACKED
			upstream.release(p, n, a);
#else
			invalidate(p, std::max(n, Size{1}) + guard);
#endif
			r->pointer = nullptr;
			usage.remove(n);
			usage.unused += n;
			return true;
		}
		return false;
	}

	void Arena::reset() noexcept {
#ifdef LADYBYTE_SYSTEM_BACKED
		for (auto r = last; r; r = r->previous) {
			if (r->pointer) {
				upstream.release(r->pointer, r->size, r->alignment);
			}
		}
#endif
		last = nullptr;
		usage.frees += usage.active;
		usage.current = usage.active = 0;
		used = usage.metadata = usage.unused = 0;
		invalidate(storage, capacity);
	}

	struct Pool::Slot {
		Size next, size, alignment;
		void* pointer;
	};

	Pool::Pool(Allocator& parent, Size bytes, Size blocks, Size a)
	    : upstream(check(parent)),
	      storage(nullptr),
	      slots(nullptr),
	      block(require(bytes)),
	      count(require(blocks)),
	      alignment(std::max(a, DefaultAlignment)) {
		if (!validAlignment(a)) {
			throw std::invalid_argument("Invalid pool alignment");
		}
		stride = require(alignUp(require(checkedAdd(block, guard)), alignment));
		auto bytesNeeded = require(checkedMultiply(count, stride));
		usage.metadata = require(checkedMultiply(count, sizeof(Slot)));
		usage.reserved = usage.committed = require(checkedAdd(bytesNeeded, usage.metadata));
		storage = static_cast<Byte*>(parent.allocate(bytesNeeded, alignment));
		try {
			slots = static_cast<Slot*>(parent.allocate(usage.metadata, alignof(Slot)));
		} catch (...) {
			parent.deallocate(storage, bytesNeeded, alignment);
			throw;
		}
		std::uninitialized_value_construct_n(slots, count);
		reset();
	}

	Pool::~Pool() {
		reset();
		upstream.deallocate(slots, usage.metadata, alignof(Slot));
		expose(storage, count * stride);
		upstream.deallocate(storage, count * stride, alignment);
	}

	void Pool::reset() noexcept {
		for (Size i = 0; i < count; ++i) {
			auto& slot = slots[i];
			if (slot.pointer) {
#ifdef LADYBYTE_SYSTEM_BACKED
				upstream.release(slot.pointer, slot.size, slot.alignment);
#endif
				usage.remove(slot.size);
			}
			slot = {i + 1, 0, 0, nullptr};
		}
		head = usage.unused = 0;
		invalidate(storage, count * stride);
	}

	void* Pool::tryAllocate(Size n, Size a, Source source) noexcept {
		if (head == count || !validAlignment(a) || a > alignment || n > block) {
			++usage.failed;
			return nullptr;
		}
#ifdef LADYBYTE_SYSTEM_BACKED
		void* p = upstream.tryAllocate(n, a, source);
		if (!p) {
			++usage.failed;
			return nullptr;
		}
#else
		void* p = storage + head * stride;
		fresh(p, n);
#endif
		auto& slot = slots[head];
		head = slot.next;
		slot = {count, n, a, p};
		usage.add(n);
		usage.unused += stride - n;
		return p;
	}

	bool Pool::release(void* p, Size n, Size a) noexcept {
		if (!p) {
			return true;
		}
#ifdef LADYBYTE_SYSTEM_BACKED
		Size i = 0;
		while (i < count && slots[i].pointer != p) {
			++i;
		}
#else
		auto i = (reinterpret_cast<std::uintptr_t>(p) - reinterpret_cast<std::uintptr_t>(storage)) /
		         stride;
#endif
		if (i >= count) {
			return false;
		}
		auto& slot = slots[i];
		if (slot.pointer != p || slot.size != n || slot.alignment != a) {
			return false;
		}
#ifdef LADYBYTE_SYSTEM_BACKED
		upstream.release(p, n, a);
#else
		invalidate(p, stride);
#endif
		slot = {head, 0, 0, nullptr};
		head = i;
		usage.remove(n);
		usage.unused -= stride - n;
		return true;
	}

	Arena& scratch() {
		thread_local System system;
		thread_local Arena arena(system, MiB);
		return arena;
	}
}  // namespace ladybyte::core::memory
