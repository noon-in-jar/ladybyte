#include "../../../test_thread.h"

#include <ladybyte/core/concurrency.h>

#include <atomic>
#include <memory>
#include <stdexcept>
#include <string>

#include <catch2/catch_test_macros.hpp>

using namespace ladybyte::core;
using namespace ladybyte::core::concurrency;
using namespace std::chrono_literals;

TEST_CASE("Inline and manual executors accept move-only work") {
	InlineExecutor immediate;
	Executor& executor = immediate;
	int sum = 0;
	REQUIRE(executor.execute([value = std::make_unique<int>(2), &sum] {
		sum += *value;
	}));
	REQUIRE(sum == 2);
	REQUIRE(executor.execute({}).error() == Error::InvalidJob);
	REQUIRE(executor
	            .execute([] {
		            throw std::runtime_error("job");
	            })
	            .error() == Error::JobFailed);

	ManualExecutor manual;
	REQUIRE(manual.execute([&, value = std::make_unique<int>(3)] {
		sum += *value;
		(void)manual.execute([&] {
			sum += 4;
		});
	}));
	REQUIRE(sum == 2);
	REQUIRE(manual.runPending() == 1);
	REQUIRE(sum == 5);
	REQUIRE(manual.pendingCount() == 1);
	REQUIRE(manual.runOne());
	REQUIRE(sum == 9);
	REQUIRE_FALSE(manual.runOne());
}

TEST_CASE("Concurrent queue enforces capacity and drains after close") {
	ConcurrentQueue<std::unique_ptr<int>> queue(2);
	REQUIRE(queue.push(std::make_unique<int>(1)));
	REQUIRE(queue.push(std::make_unique<int>(2)));
	REQUIRE_FALSE(queue.push(std::make_unique<int>(3)));
	queue.close();
	REQUIRE(queue.closed());
	REQUIRE_FALSE(queue.push(std::make_unique<int>(4)));
	REQUIRE(queue.size() == 2);
	REQUIRE(**queue.waitPop() == 1);
	REQUIRE(**queue.tryPop() == 2);
	REQUIRE(queue.empty());
	REQUIRE_FALSE(queue.waitPop());
}

TEST_CASE("Queue close wakes consumers waiting for work") {
	if (!detail::blockingAllowed()) {
		return;
	}
	ConcurrentQueue<int> queue;
	std::atomic<int> drained{};
	std::promise<void> firstEntered, secondEntered;
	auto consume = [&](std::promise<void>& entered) {
		entered.set_value();
		if (!queue.waitPop()) {
			++drained;
		}
	};
	TestThread first(consume, std::ref(firstEntered));
	TestThread second(consume, std::ref(secondEntered));
	firstEntered.get_future().wait();
	secondEntered.get_future().wait();
	queue.close();
	first.join();
	second.join();
	REQUIRE(drained.load() == 2);
}

TEST_CASE("Thread pool drains and delivers values and exceptions") {
	ThreadPool pool(2);
	if (!pool.workerCount()) {
		REQUIRE(pool.execute([] {}).error() == Error::Unavailable);
		REQUIRE(pool.submit([] {
			            return 1;
		            })
		            .error() == Error::Unavailable);
		return;
	}
	REQUIRE(pool.workerCount() == 2);
	auto value = pool.submit([owned = std::make_unique<int>(41)] {
		return *owned + 1;
	});
	auto exception = pool.submit([] {
		throw std::runtime_error("from task");
	});
	int target = 7;
	auto reference = pool.submit([&]() -> int& {
		return target;
	});
	REQUIRE(pool.execute([] {
		throw std::runtime_error("fire and forget");
	}));
	auto completion = pool.submit([] {});
	pool.shutdown();
	pool.shutdown();
	REQUIRE(value);
	REQUIRE(value->ready());
	REQUIRE(value->waitFor(0ns));
	value->wait();
	REQUIRE(value->get() == 42);
	REQUIRE_FALSE(value->ready());
	REQUIRE_THROWS_AS(value->get(), std::future_error);
	REQUIRE(exception);
	REQUIRE_THROWS_AS(exception->get(), std::runtime_error);
	REQUIRE(reference);
	REQUIRE(&reference->get() == &target);
	REQUIRE(completion);
	completion->get();
	REQUIRE(pool.pendingCount() == 0);
	REQUIRE(pool.activeCount() == 0);
	REQUIRE(pool.execute([] {}).error() == Error::Closed);
}

TEST_CASE("CancelPending abandons queued tasks and lets active jobs finish") {
	ThreadPool pool(1);
	if (!pool.workerCount()) {
		return;
	}
	std::promise<void> entered, cancelNow;
	auto start = entered.get_future();
	auto release = cancelNow.get_future();
	auto active = pool.submit([&] {
		entered.set_value();
		release.wait();
		pool.shutdown(ShutdownMode::CancelPending);
		return 17;
	});
	if (!active) {
		FAIL("The initial task was rejected");
	}
	start.wait();

	auto pending = pool.submit([] {
		return 5;
	});
	const auto activeCount = pool.activeCount();
	const auto pendingCount = pool.pendingCount();
	const bool readyBeforeCancel = pending && pending->waitFor(1ms);
	cancelNow.set_value();
	pool.waitIdle();
	pool.shutdown();

	REQUIRE(activeCount == 1);
	REQUIRE(pendingCount == 1);
	REQUIRE_FALSE(readyBeforeCancel);
	REQUIRE(active->get() == 17);
	REQUIRE(pending);
	REQUIRE(pending->ready());
	try {
		(void)pending->get();
		FAIL("The cancelled task returned a value");
	} catch (const std::future_error& error) {
		REQUIRE(error.code() == std::future_errc::broken_promise);
	}
}
