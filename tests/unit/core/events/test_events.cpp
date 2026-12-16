#include "../../../test_thread.h"

#include <ladybyte/core/events.h>

#include <string>

#include <catch2/catch_test_macros.hpp>

using namespace ladybyte::core;
using namespace ladybyte::core::events;
using namespace std::chrono_literals;

namespace {
	using Message = Event<std::variant<int, std::string>>;

	struct Resource : std::pmr::memory_resource {
		bool fail{};
		Size failSize{};

		void* do_allocate(Size bytes, Size alignment) override {
			if (fail || (failSize && bytes == failSize)) {
				throw std::bad_alloc();
			}
			return std::pmr::new_delete_resource()->allocate(bytes, alignment);
		}

		void do_deallocate(void* ptr, Size bytes, Size alignment) override {
			std::pmr::new_delete_resource()->deallocate(ptr, bytes, alignment);
		}

		bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override {
			return this == &other;
		}
	};

	struct WakeCounter : WakeTarget {
		int calls{};

		void wake() noexcept override {
			++calls;
		}
	};
}  // namespace

TEST_CASE("Generic events can carry variant or plain payloads") {
	Message message{42};
	REQUIRE(message.is<int>());
	REQUIRE_FALSE(message.is<std::string>());
	REQUIRE_FALSE(message.is<double>());
	REQUIRE(*message.get<int>() == 42);

	struct Metadata {
		int source;
	};

	Event<int, Metadata> plain{11, {7}};
	REQUIRE(*plain.get<int>() == 11);
	REQUIRE_FALSE(plain.is<std::string>());
	REQUIRE(plain.metadata.source == 7);
}

TEST_CASE("Generic queue coalesces through a caller policy and uses its resource") {
	Resource resource;
	EventQueue<Message> queue(1, &resource, [](const Message& old, Message& incoming) {
		if (!old.is<int>() || !incoming.is<int>()) {
			return false;
		}
		incoming.payload = *old.get<int>() + *incoming.get<int>();
		return true;
	});
	auto wake = std::make_shared<WakeCounter>();
	queue.setWakeTarget(wake);
	const auto timestamp = time::now();
	REQUIRE(queue.publish({2}) == Publication::Published);
	REQUIRE(queue.publish({3, {timestamp}}) == Publication::Merged);
	REQUIRE(queue.publish({std::string{"full"}}) == Publication::Full);
	REQUIRE(queue.take(0).empty());

	// Target the event buffer. MSVC Debug also allocates iterator bookkeeping
	// when constructing an empty vector, inside its noexcept constructor.
	resource.failSize = sizeof(Message);
	REQUIRE_THROWS_AS(queue.take(1), std::bad_alloc);
	resource.failSize = 0;
	queue.shutdown();
	REQUIRE(queue.wait(0ns));
	auto batch = queue.take(1);
	REQUIRE(batch.get_allocator().resource() == &resource);
	REQUIRE(batch.size() == 1);
	REQUIRE(*batch.front().get<int>() == 5);
	REQUIRE(batch.front().metadata.timestamp == timestamp);
	REQUIRE(batch.front().metadata.sequence == 2);
	REQUIRE(queue.stats().rejected == 1);
	REQUIRE(queue.empty());
	REQUIRE_FALSE(queue.wait(0ns));
	REQUIRE(wake->calls == 3);
}

TEST_CASE("Allocation failure rejects a publication without advancing sequence") {
	Resource resource;
	EventQueue<Message> queue(0, &resource);
	resource.fail = true;
	auto result = Publication::Published;
	for (int i = 0; i < 4096 && result == Publication::Published; ++i) {
		result = queue.publish({4});
	}
	REQUIRE(result == Publication::NoMemory);
	const auto succeeded = queue.size();
	REQUIRE(queue.stats().rejected == 1);
	resource.fail = false;
	REQUIRE(queue.publish({5}) == Publication::Published);
	REQUIRE(queue.take().back().metadata.sequence == succeeded + 1);
}

TEST_CASE("Generic dispatcher supports typed listeners and dispatch decisions") {
	Dispatcher<Message> dispatcher;
	auto all = dispatcher.subscribeAll([](const Message&, DispatchContext& context) {
		REQUIRE(context.handled());
		REQUIRE(context.preventDefault());
	});
	auto typed = dispatcher.subscribe<int>(
	    [](int value, DispatchContext& context) {
		    REQUIRE(value == 5);
		    context.markHandled();
	    },
	    {-1});
	REQUIRE(dispatcher.dispatch({5}).prevented());

	auto stop = dispatcher.subscribe<int>(
	    [](int, DispatchContext& context) {
		    context.stopPropagation();
	    },
	    {-2});
	REQUIRE(dispatcher.dispatch({5}).stopped());

	dispatcher.clear();
	REQUIRE_FALSE(typed.active());
	REQUIRE_FALSE(all.active());
	REQUIRE_FALSE(stop.active());
	dispatcher.shutdown();
	REQUIRE_FALSE(dispatcher.subscribe<int>([](int) {}).active());
}

TEST_CASE("Signals disconnect scoped callbacks during synchronous emission") {
	Signal<int> signal;
	Subscription later;
	Subscription added;
	int sum = 0;
	auto first = signal.connect([&](int value) {
		sum += value;
		later.reset();
		if (!added.active()) {
			added = signal.connect([&](int next) {
				sum += next;
			});
		}
	});
	later = signal.connect([](int) {
		FAIL();
	});
	signal.emit(3);
	REQUIRE(sum == 3);
	signal.emit(4);
	REQUIRE(sum == 11);
	REQUIRE_FALSE(later.active());
	signal.disconnectAll();
	REQUIRE(signal.empty());
	REQUIRE_FALSE(first.active());
	REQUIRE_FALSE(added.active());
	Subscription surviving;
	{
		Signal<> scoped;
		surviving = scoped.connect([] {});
		REQUIRE(surviving.active());
	}
	REQUIRE_FALSE(surviving.active());
}

TEST_CASE("Concurrent producers serialize publication", "[events]") {
	EventQueue<Message> queue;
	auto producer = [&] {
		for (int i = 0; i < 5000; ++i) {
			queue.publish({4});
		}
	};
	{
		TestThread a(producer), b(producer), c(producer);
	}
	REQUIRE(queue.size() == 15000);
	for (u64 sequence = 1; sequence <= 15000; ++sequence) {
		auto event = queue.pop();
		REQUIRE(event);
		REQUIRE(event->metadata.sequence == sequence);
	}
	queue.wake();
	REQUIRE(queue.wait(0ns));
	TestThread stop([&] {
		queue.shutdown();
	});
	REQUIRE_FALSE(queue.wait(1s));
	REQUIRE(queue.publish({5}) == Publication::Closed);
}
