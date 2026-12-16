#include <ladybyte/core/concurrency/thread_pool.h>

#include <algorithm>
#include <stdexcept>

namespace ladybyte::core::concurrency {
	namespace {
		thread_local ThreadPool* currentPool = nullptr;
	}

	ThreadPool::ThreadPool(Size count) {
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
		(void)count;
#else
		if (!detail::blockingAllowed()) {
			return;
		}

		jobs = std::make_unique<Queue>();
		count = std::max<Size>(1, count);
		workers.reserve(count);
		try {
			for (Size i = 0; i < count; ++i) {
				workers.emplace_back([this] {
					work();
				});
			}
		} catch (...) {
			shutdown(ShutdownMode::CancelPending);
			throw;
		}
#endif
	}

	ThreadPool::~ThreadPool() {
		shutdown();
	}

	Result<void> ThreadPool::execute(Job job) {
		if (!job) {
			return std::unexpected(Error::InvalidJob);
		}
		{
			std::lock_guard lock(mutex);
			if (stopped) {
				return std::unexpected(Error::Closed);
			}
			if (workers.empty()) {
				return std::unexpected(Error::Unavailable);
			}
			try {
				jobs->push_back(std::move(job));
			} catch (const std::bad_alloc&) {
				return std::unexpected(Error::NoMemory);
			}
		}
		available.notify_one();
		return {};
	}

	void ThreadPool::work() {
		currentPool = this;
		for (;;) {
			{
				Job job;
				{
					std::unique_lock lock(mutex);
					available.wait(lock, [&] {
						return stopped || !jobs->empty();
					});
					if (!jobs || jobs->empty()) {
						return;
					}

					job = std::move(jobs->front());
					jobs->pop_front();
					++active;
				}

				try {
					job();
				} catch (...) {
					// A packaged task sends its exception through the future.
					// Exceptions from fire-and-forget jobs stay on the worker.
				}
			}

			bool becameIdle;
			{
				std::lock_guard lock(mutex);
				--active;
				becameIdle = !active && (!jobs || jobs->empty());
			}
			if (becameIdle) {
				idle.notify_all();
			}
		}
	}

	void ThreadPool::waitIdle() {
		if (currentPool == this) {
			throw std::logic_error("A worker cannot wait for its own pool to become idle");
		}

		std::unique_lock lock(mutex);
		const auto finished = [&] {
			return !active && (!jobs || jobs->empty());
		};
		if (!finished()) {
			detail::requireBlockingAllowed();
			idle.wait(lock, finished);
		}
	}

	void ThreadPool::shutdown(ShutdownMode mode) {
		const bool fromWorker = currentPool == this;
		if (!fromWorker && !workers.empty()) {
			detail::requireBlockingAllowed();
		}

		std::unique_ptr<Queue> discarded;
		{
			std::lock_guard lock(mutex);
			stopped = true;
			if (mode == ShutdownMode::CancelPending) {
				discarded = std::move(jobs);
			}
		}
		available.notify_all();
		discarded.reset();
		idle.notify_all();

		if (!fromWorker) {
			std::lock_guard lock(joinMutex);
			for (auto& worker : workers) {
				if (worker.joinable()) {
					worker.join();
				}
			}
		}
	}

	Size ThreadPool::workerCount() const noexcept {
		return workers.size();
	}

	Size ThreadPool::pendingCount() const {
		std::lock_guard lock(mutex);
		return jobs ? jobs->size() : 0;
	}

	Size ThreadPool::activeCount() const {
		std::lock_guard lock(mutex);
		return active;
	}
}  // namespace ladybyte::core::concurrency
