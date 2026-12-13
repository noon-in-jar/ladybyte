#include <catch2/catch_test_macros.hpp>
#include <ladybyte/core/memory.h>
#include <random>
#include <thread>
using namespace ladybyte::core::memory;
using namespace ladybyte::core::memory::literals;
TEST_CASE("Checked bytes and pages") {
	STATIC_REQUIRE(2_MiB == 2048_KiB);
	STATIC_REQUIRE(!checkedAdd(SIZE_MAX, 1));
	STATIC_REQUIRE(!checkedMultiply(SIZE_MAX, 2));
	STATIC_REQUIRE(!alignUp(SIZE_MAX, 8));
	STATIC_REQUIRE(!alignUp(2, 3));
	STATIC_REQUIRE(alignUp(17, 16) == 32);
	char data[] = "hello";
	memmove(data + 1, data, 4);
	CHECK(memcmp(data, "hhell", 5) == 0);
	secureZero(data, 5);
	CHECK(data[4] == 0);
	Pages pages;
	auto  info = pageInfo();
	auto  n	   = info.pageSize;
	CHECK_FALSE(pages.reserve(n - 1));
	if (!info.reservation) {
		CHECK_FALSE(pages.reserve(n));
		return;
	}
	REQUIRE(pages.reserve(2 * n));
	CHECK_FALSE(pages.commit(1, n));
	CHECK_FALSE(pages.commit(n, 2 * n));
	REQUIRE(pages.commit(0, n));
	zero(pages.data(), n);
	CHECK(pages.protect(0, n, Access::Read));
	CHECK(pages.decommit(0, n));
	CHECK(pages.commit(0, n));
	CHECK(pages.release());
}
TEST_CASE("Raw storage and PMR ownership") {
	System s;
	CHECK_FALSE(s.tryAllocate(SIZE_MAX));
	CHECK_FALSE(s.tryAllocate(8, 3));
	auto p = s.tryAllocate(4, 64);
	REQUIRE(p);
	CHECK(aligned(p, 64));
	memset(p, 42, 4);
	auto q = s.resize(p, 4, 8, 64);
	REQUIRE(q);
	CHECK(*static_cast<char *>(q) == 42);
	s.release(q, 8, 64);
	{
		Frame  frame(s, 4_KiB);
		Buffer buffer(&s);
		buffer.resize(32);
		auto x = makeUnique<int>(frame, 7);
		CHECK(*x == 7);
		x.reset();
		frame.nextFrame();
		CHECK(frame.stats().active == 0);
		Weak<int> weak;
		{
			auto value = makeShared<int>(s, 9);
			weak	   = value;
			CHECK(*weak.lock() == 9);
		}
		CHECK(weak.expired());
		Resources<int> table(s);
		auto		   old = table.create(5);
		CHECK(table.erase(old));
		auto next = table.create(6);
		CHECK_FALSE(table.get(old));
		CHECK(*table.get(next) == 6);
		Stack stack(s, 1_KiB);
		auto  first = stack.tryAllocate(5);
		REQUIRE(first);
		{
			Temporary temp(stack, 8);
			CHECK_FALSE(stack.release(first, 5));
		}
		CHECK(stack.release(first, 5));
		CHECK_FALSE(stack.tryAllocate(1_KiB));
	}
	CHECK(s.stats().active == 0);
}
TEST_CASE("Random pool reuse and scratch isolation") {
	System s;
	Pool   pool(s, 64, 32, 64);
	CHECK_FALSE(pool.tryAllocate(65));
	CHECK_FALSE(pool.tryAllocate(4, 128));
	std::mt19937 rng(42);
	void		*live[32]{};
	for (int j = 0; j < 5000; j++) {
		auto &p = live[rng() % 32];
		if (p) {
			REQUIRE(pool.release(p, 33, 64));
			CHECK_FALSE(pool.release(p, 33, 64));
			p = nullptr;
		} else {
			p = pool.tryAllocate(33, 64);
			REQUIRE(p);
			CHECK(aligned(p, 64));
			memset(p, 1, 33);
		}
	}
	pool.reset();
	CHECK(pool.stats().active == 0);
	auto		mainArena = &scratch();
	bool		isolated  = false;
	std::thread t([&] {
		isolated = &scratch() != mainArena;
		Temporary temp(scratch(), 32);
		scratch().stats();
	});
	t.join();
	CHECK(isolated);
}
struct Events {
	unsigned	counts[32]{};
	static void record(Event e, const Allocation &, void *user) noexcept {
		++static_cast<Events *>(user)->counts[unsigned(e)];
	}
	unsigned operator[](Event e) const {
		return counts[unsigned(e)];
	}
};
TEST_CASE("Context reports failures, validation and leaks") {
	Events	events;
	Context context({.capacity	 = 4,
					 .quarantine = 1,
					 .stackTrace = true,
					 .report	 = Events::record,
					 .user		 = &events});
	auto   &a = context.bind(Tag::Audio);
	auto   &b = context.bind(Tag::UI);
#if LADYBYTE_MEMORY_BUDGETS
	context.limits(Tag::Audio, 3, 8);
	CHECK_FALSE(a.tryAllocate(9));
	CHECK(events[Event::HardLimit] == 1);
#endif
	auto mark = context.checkpoint();
	auto p	  = a.tryAllocate(7, 128);
	REQUIRE(p);
	CHECK(aligned(p, 128));
#if LADYBYTE_MEMORY_BUDGETS
	CHECK(events[Event::SoftLimit] == 1);
#endif
	Allocation copy[1];
	CHECK(context.snapshot(copy, mark) == 1);
	CHECK(copy[0].pointer == p);
#if LADYBYTE_MEMORY_TRACKING
	CHECK(copy[0].source.line() > 0);
#endif
#if LADYBYTE_MEMORY_STACKTRACE
	CHECK(copy[0].trace[0]);
#endif
	CHECK_FALSE(a.release(&events, 7, 128));
	CHECK_FALSE(b.release(p, 7, 128));
	CHECK_FALSE(a.release(p, 8, 128));
	CHECK_FALSE(a.release(p, 7, 64));
	CHECK(a.release(p, 7, 128));
	CHECK_FALSE(a.release(p, 7, 128));
	CHECK(events[Event::InvalidFree] == 1);
	CHECK(events[Event::WrongAllocator] == 1);
	CHECK(events[Event::DoubleFree] == 1);
	CHECK(events[Event::SizeMismatch] == 1);
	CHECK(events[Event::AlignmentMismatch] == 1);
#if LADYBYTE_MEMORY_QUARANTINE
	CHECK(context.stats().reserved > 0);
#endif
	context.failAfter(1);
	REQUIRE(b.tryAllocate(8));
	CHECK_FALSE(b.tryAllocate(1));
	CHECK_THROWS_AS(makeUnique<int>(b, 4), std::bad_alloc);
	CHECK(context.shutdown() == 1);
	CHECK(events[Event::Leak] == 1);
	CHECK_FALSE(b.tryAllocate(1));
	CHECK(context.stats().reserved == 0);
}
#if LADYBYTE_MEMORY_GUARDS && !defined(LB_INSTRUMENTED)
TEST_CASE("Canaries catch both edges") {
	Events	events;
	Context context({.report = Events::record, .user = &events});
	auto   &c = context.bind(Tag::Core);
	auto	p = static_cast<unsigned char *>(c.tryAllocate(5));
	REQUIRE(p);
	p[-1] = 0;
	p[5]  = 0;
	CHECK(c.release(p, 5));
	CHECK(events[Event::Underflow] == 1);
	CHECK(events[Event::Overflow] == 1);
}
#endif
TEST_CASE("Serialized context and thread policy") {
	System					   parent;
	Pool					   pool(parent, 128, 16);
	Context					   context({.capacity = 32});
	auto					  &channel = context.bind(Tag::Custom, &pool);
	std::array<std::thread, 4> workers;
	for (auto &worker: workers)
		worker = std::thread([&] {
			for (int i = 0; i < 500; i++) {
				Temporary t(channel, 8);
				zero(t.view().data(), 8);
			}
		});
	for (auto &worker: workers)
		worker.join();
	CHECK(channel.stats().allocations == 2000);
	auto p = channel.tryAllocate(2);
	REQUIRE(p);
	bool		ok = false;
	std::thread other([&] { ok = channel.release(p, 2); });
	other.join();
	CHECK(ok);
	CHECK(context.stats().active == 0);
#if LADYBYTE_MEMORY_PROFILING
	CHECK(context.threadStats().frees == 1);
	CHECK(context.profile(Tag::Custom).totalLifetime.count() > 0);
#endif
	Context restricted({.crossThread = false});
	auto   &local = restricted.bind(Tag::Core);
	auto	q	  = local.tryAllocate(4);
	REQUIRE(q);
	std::thread rejected([&] { ok = local.release(q, 4); });
	rejected.join();
	CHECK_FALSE(ok);
	CHECK(local.release(q, 4));
}
TEST_CASE("Object lifetime, unwind and independent contexts") {
	struct Counted {
		int &live;
		explicit Counted(int &count) : live(count) {
			++live;
		}
		~Counted() {
			--live;
		}
	};
	struct Throws {
		Throws() {
			throw 42;
		}
	};
	int		live = 0;
	Context a({.capacity = 1}), b({.capacity = 1});
	auto   &x = a.bind(Tag::Custom);
	auto   &y = b.bind(Tag::Custom);
	CHECK_THROWS_AS(makeUnique<Throws>(x), int);
	CHECK(x.stats().active == 0);
	{
		Intrusive<Counted> first(x, live);
		auto			   second = first;
		first					  = {};
		CHECK(second.get());
		CHECK(live == 1);
		CHECK_FALSE(x.tryAllocate(1));
		auto other = makeUnique<Counted>(y, live);
		CHECK(live == 2);
	}
	CHECK(live == 0);
	CHECK(a.shutdown() == 0);
	CHECK(b.shutdown() == 0);
}
TEST_CASE("Failure preserves old contents and upstream accounting") {
	System	system;
	Context context;
	auto   &channel = context.bind(Tag::Assets, &system);
	auto	p		= static_cast<char *>(channel.tryAllocate(1));
	REQUIRE(p);
	*p = 17;
	context.failAfter(0);
	CHECK_FALSE(channel.resize(p, 1, 16));
	CHECK(*p == 17);
	CHECK(channel.release(p, 1));
	context.failAfter(1);
	CHECK_THROWS_AS(Pool(channel, 8, 2), std::bad_alloc);
	CHECK(system.stats().active == 0);
	CHECK_THROWS_AS(Pool(system, SIZE_MAX, 2), std::bad_alloc);
}
TEST_CASE("Linear boundaries and zero-size allocations") {
	System s;
	Arena  arena(s, 2048);
	CHECK_FALSE(arena.tryAllocate(SIZE_MAX));
	CHECK_FALSE(arena.tryAllocate(7, 3));
	auto x = arena.tryAllocate(0);
	auto y = arena.tryAllocate(0);
	REQUIRE(x);
	REQUIRE(y);
	CHECK(x != y);
	CHECK(arena.release(x, 0));
	CHECK_FALSE(arena.release(x, 0));
	arena.reset();
	CHECK(arena.stats().frees == 2);
	Pool pool(s, 8, 1);
	auto block = pool.tryAllocate(8);
	REQUIRE(block);
	CHECK_FALSE(pool.tryAllocate(1));
	CHECK_FALSE(pool.release(block, 7));
	CHECK(pool.release(block, 8));
}
