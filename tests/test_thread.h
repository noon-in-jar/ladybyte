#pragma once

#include <atomic>
#include <functional>
#include <memory>
#include <thread>
#include <type_traits>
#include <utility>

// Cooperatively stop and join test workers during assertion unwinding.
// The macOS 15 CI SDK lacks std::jthread and std::stop_token.
class TestThread {
public:
	explicit TestThread() = default;

	template <typename Function, typename... Args>
	explicit TestThread(Function&& fn, Args&&... args)
	    : done_(std::make_shared<std::atomic_bool>(false)),
	      thread_([done = done_,
		           fn = std::forward<Function>(fn),
		           ... args = std::forward<Args>(args)]() mutable {
		      if constexpr (std::is_invocable_v<Function, const std::atomic_bool&, Args...>) {
			      std::invoke(fn, std::as_const(*done), std::move(args)...);
		      } else {
			      std::invoke(fn, std::move(args)...);
		      }
	      }) {}

	TestThread(TestThread&&) noexcept = default;

	TestThread& operator=(TestThread&& other) noexcept {
		if (this != &other) {
			finish();
			done_ = std::move(other.done_);
			thread_ = std::move(other.thread_);
		}
		return *this;
	}

	~TestThread() {
		finish();
	}

	void join() {
		thread_.join();
	}

private:
	void finish() {
		if (thread_.joinable()) {
			done_->store(true);
			thread_.join();
		}
	}

	std::shared_ptr<std::atomic_bool> done_;
	std::thread thread_;
};
