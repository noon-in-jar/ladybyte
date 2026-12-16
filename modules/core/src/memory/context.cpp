#include "sanitizer.h"

#include <ladybyte/core/diagnostics/emergency.h>
#include <ladybyte/core/memory/context.h>
#include <ladybyte/core/time/clock.h>
#include <ladybyte/core/types.h>

#include <exception>
#include <stdexcept>
#if LADYBYTE_MEMORY_STACKTRACE
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#elif __has_include(<execinfo.h>)
#include <execinfo.h>
#else
#error Stack capture unavailable on this target
#endif
#endif
namespace ladybyte::core::memory {
	struct Context::Entry {
		Allocation info{};
		void* raw{};
		Size bytes{}, alignment{}, guard{};
		u64 retired{};
#if LADYBYTE_MEMORY_PROFILING
		time::TimePoint birth{};
		ThreadData* origin{};
#endif
	};

	Context::Context(Config options)
	    : config(options),
	      entries(std::make_unique<Entry[]>(options.capacity)) {
		if (!config.capacity) {
			throw std::invalid_argument("Empty tracking table");
		}
#if LADYBYTE_MEMORY_PROFILING
		if (config.profiling) {
			threads = std::make_unique<ThreadData[]>(config.capacity);
		}
#endif
#if !LADYBYTE_MEMORY_QUARANTINE
		config.quarantine = 0;
#endif
		usage.metadata = sizeof(*this) + config.capacity * sizeof(Entry) +
		                 (threads ? config.capacity * sizeof(ThreadData) : 0);
		for (Size i = 0; i < channels.size(); ++i) {
			auto& c = channels[i];
			c.tag = Tag(i);
			c.context = this;
			c.parent = &system;
		}
	}

	Context::~Context() {
		shutdown();
	}

	Channel& Context::channel(Tag tag) {
		return channels.at(static_cast<unsigned>(tag));
	}

	Channel& Context::bind(Tag tag, Allocator* upstream) {
		std::lock_guard lock(mutex);
		auto& c = channel(tag);
		if (upstream && c.parent != upstream) {
			if (c.profile.usage.allocations || upstream->capabilities().order != Order::Arbitrary ||
			    dynamic_cast<Channel*>(upstream)) {
				throw std::invalid_argument("Invalid upstream or already used tag");
			}
			c.parent = upstream;
		}
		return c;
	}

	void Context::limits(Tag tag, Size soft, Size hard) {
#if LADYBYTE_MEMORY_BUDGETS
		std::lock_guard lock(mutex);
		auto& c = channel(tag);
		c.soft = soft;
		c.hard = hard;
#else
		throw std::logic_error("Build with LADYBYTE_MEMORY_BUDGETS");
#endif
	}

	void Context::failAfter(Size n) {
		std::lock_guard lock(mutex);
		remaining = n;
	}

	void Context::report(Event event, const Allocation& a) const noexcept {
		if (config.report) {
			config.report(event, a, config.user);
		}
	}

	void Context::discard(Entry& e) noexcept {
		expose(e.raw, e.bytes);
		auto& c = channel(e.info.tag);
		c.parent->release(e.raw, e.bytes, e.alignment);
		usage.reserved -= e.bytes;
		c.profile.usage.reserved -= e.bytes;
		usage.committed = usage.reserved;
		c.profile.usage.committed = c.profile.usage.reserved;
		e.raw = nullptr;
	}

	void Context::drainOne() noexcept {
		Entry* oldest = nullptr;
		for (Size i = 0; i < config.capacity; ++i) {
			auto& e = entries[i];
			if (e.raw && e.retired && (!oldest || e.retired < oldest->retired)) {
				oldest = &e;
			}
		}
		if (oldest) {
			discard(*oldest);
			--held;
		}
	}

	void* Context::allocate(Channel& c, Size n, Size a, Source source) noexcept {
		std::lock_guard lock(mutex);
		Allocation info{nullptr, n, a, c.tag, 0, std::this_thread::get_id()};
#if LADYBYTE_MEMORY_TRACKING
		if (config.tracking) {
			info.source = source;
		}
#endif
		auto& stats = c.profile.usage;
		auto fail = [&](Event event = Event::Failed) -> void* {
			++usage.failed;
			++stats.failed;
			report(event, info);
			if (config.failure == Failure::Terminate) {
				diagnostics::emergencyWrite("Ladybyte allocation failed\n");
				std::terminate();
			}
			return nullptr;
		};
		if (closed || !remaining || !validAlignment(a) || usage.active == config.capacity) {
			return fail();
		}
#if LADYBYTE_MEMORY_BUDGETS
		if (n > c.hard || stats.current > c.hard - n) {
			return fail(Event::HardLimit);
		}
#endif
		Size guard = 0;
#if LADYBYTE_MEMORY_GUARDS
		if (config.guards) {
			guard = 16;
		}
#endif
		auto alignment = guard ? std::max(a, DefaultAlignment) : a;
		auto offset = guard ? std::max(guard, alignment) : 0;
		auto size = checkedAdd(std::max(n, Size{1}), offset);
		if (!size) {
			return fail();
		}
		size = checkedAdd(*size, guard);
		if (!size || !checkedAdd(usage.reserved, *size)) {
			return fail();
		}
		if (usage.active + held == config.capacity) {
			drainOne();
		}
		while (entries[next].raw) {
			next = (next + 1) % config.capacity;
		}
		auto raw = c.parent->tryAllocate(*size, alignment, source);
		while (!raw && held) {
			drainOne();
			raw = c.parent->tryAllocate(*size, alignment, source);
		}
		if (!raw) {
			return fail();
		}
		auto p = static_cast<Byte*>(raw) + offset;
#if LADYBYTE_MEMORY_GUARDS
		if (guard) {
			memset(p - guard, 0xa7, guard);
			memset(p + n, 0xb9, guard);
			invalidate(raw, offset);
			invalidate(p + n, guard);
		}
#endif
#if LADYBYTE_MEMORY_FILL
		if (config.fill) {
			memset(p, 0xcd, n);
			fresh(p, n);
		}
#endif
		info.pointer = p;
		info.id = ++sequence;
#if LADYBYTE_MEMORY_STACKTRACE
		if (config.stackTrace) {
#ifdef _WIN32
			CaptureStackBackTrace(1, 16, info.trace.data(), nullptr);
#else
			backtrace(info.trace.data(), 16);
#endif
		}
#endif
		auto& e = entries[next];
		next = (next + 1) % config.capacity;
		e = {info, raw, *size, alignment, guard};
#if LADYBYTE_MEMORY_PROFILING
		if (config.profiling) {
			e.birth = time::now();
			Size i = 0;
			while (i < threadCount && threads[i].thread != info.thread) {
				++i;
			}
			if (i < config.capacity) {
				if (i == threadCount) {
					threads[threadCount++].thread = info.thread;
				}
				e.origin = &threads[i];
				e.origin->usage.add(n);
			}
		}
#endif
		for (auto counter : {&usage, &stats}) {
			counter->add(n);
			counter->reserved += *size;
			counter->committed = counter->reserved;
			counter->unused += *size - n;
		}
		if (remaining != SIZE_MAX) {
			--remaining;
		}
#if LADYBYTE_MEMORY_BUDGETS
		if (stats.current > c.soft) {
			report(Event::SoftLimit, info);
		}
#endif
#if LADYBYTE_MEMORY_PROFILING
		if (config.profiling) {
			report(Event::Allocated, info);
		}
#endif
		return p;
	}

	bool Context::free(Channel& c, void* p, Size n, Size a) noexcept {
		if (!p) {
			return true;
		}
		std::lock_guard lock(mutex);
		Entry* found = nullptr;
		bool stale = false;
		for (Size i = 0; i < config.capacity; ++i) {
			auto& e = entries[i];
			if (e.info.pointer != p) {
				continue;
			}
			if (e.retired) {
				stale = true;
				continue;
			}
			found = &e;
			break;
		}
		if (!found) {
			report(stale ? Event::DoubleFree : Event::InvalidFree, {p, n, a, c.tag});
			return false;
		}
		auto& e = *found;
		auto& info = e.info;
		auto reject = [&](Event event) {
			report(event, info);
			return false;
		};
		if (info.tag != c.tag) {
			return reject(Event::WrongAllocator);
		}
		if (!config.crossThread && info.thread != std::this_thread::get_id()) {
			return reject(Event::WrongThread);
		}
		if (info.size != n) {
			return reject(Event::SizeMismatch);
		}
		if (info.alignment != a) {
			return reject(Event::AlignmentMismatch);
		}
#if LADYBYTE_MEMORY_GUARDS
		if (e.guard) {
			auto bytes = static_cast<unsigned char*>(p);
			known(bytes - e.guard, e.guard);
			known(bytes + n, e.guard);
			if (!std::all_of(bytes - e.guard, bytes, [](auto x) {
				    return x == 0xa7;
			    })) {
				report(Event::Underflow, info);
			}
			if (!std::all_of(bytes + n, bytes + n + e.guard, [](auto x) {
				    return x == 0xb9;
			    })) {
				report(Event::Overflow, info);
			}
		}
#endif
#if LADYBYTE_MEMORY_FILL
		if (config.fill) {
			memset(p, 0xdd, n);
		}
#endif
#if LADYBYTE_MEMORY_PROFILING
		if (config.profiling) {
			auto lifetime = std::chrono::duration_cast<time::Nanoseconds>(time::now() - e.birth);
			c.profile.totalLifetime += lifetime;
			c.profile.longestLifetime = std::max(c.profile.longestLifetime, lifetime);
			if (e.origin) {
				e.origin->usage.remove(n);
			}
			report(Event::Freed, info);
		}
#endif
		for (auto counter : {&usage, &c.profile.usage}) {
			counter->remove(n);
			counter->unused -= e.bytes - n;
		}
		e.retired = ++retired;
		if (config.quarantine) {
			invalidate(e.raw, e.bytes);
			if (++held > config.quarantine) {
				drainOne();
			}
		} else {
			discard(e);
		}
		return true;
	}

	Stats Context::stats() const {
		std::lock_guard lock(mutex);
		return usage;
	}

	Profile Context::profile(Tag tag) const {
		std::lock_guard lock(mutex);
		return channels.at(unsigned(tag)).profile;
	}

	Stats Context::threadStats(std::thread::id id) const {
		std::lock_guard lock(mutex);
		for (Size i = 0; i < threadCount; i++) {
			if (threads[i].thread == id) {
				return threads[i].usage;
			}
		}
		return {};
	}

	u64 Context::checkpoint() const {
		std::lock_guard lock(mutex);
		return sequence;
	}

	Size Context::snapshot(std::span<Allocation> out, u64 since) const {
		std::lock_guard lock(mutex);
		Size count = 0;
		for (Size i = 0; i < config.capacity; ++i) {
			auto& e = entries[i];
			if (e.raw && !e.retired && e.info.id > since) {
				if (count < out.size()) {
					out[count] = e.info;
				}
				++count;
			}
		}
		return count;
	}

	Size Context::shutdown() noexcept {
		std::lock_guard lock(mutex);
		if (closed) {
			return 0;
		}
		closed = true;
		Size leaks = usage.active;
		for (Size i = 0; i < config.capacity; ++i) {
			auto& e = entries[i];
			if (!e.raw) {
				continue;
			}
			if (!e.retired) {
				report(Event::Leak, e.info);
				usage.remove(e.info.size);
				channel(e.info.tag).profile.usage.remove(e.info.size);
#if LADYBYTE_MEMORY_PROFILING
				if (e.origin) {
					e.origin->usage.remove(e.info.size);
				}
#endif
			}
			discard(e);
			e.retired = ++retired;
		}
		usage.unused = held = 0;
		for (auto& c : channels) {
			c.profile.usage.unused = 0;
		}
		return leaks;
	}

	void* Channel::tryAllocate(Size n, Size a, Source s) noexcept {
		return context->allocate(*this, n, a, s);
	}

	bool Channel::release(void* p, Size n, Size a) noexcept {
		return context->free(*this, p, n, a);
	}

	Stats Channel::stats() const {
		return context->profile(tag).usage;
	}
}  // namespace ladybyte::core::memory
