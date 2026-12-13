/// @file
/// @brief A fixed-size background executor.
#pragma once

#include <condition_variable>
#include <deque>
#include <ladybyte/core/concurrency/executor.h>
#include <ladybyte/core/concurrency/task.h>
#include <ladybyte/core/export.h>
#include <ladybyte/core/types.h>
#include <mutex>
#include <thread>
#include <vector>

namespace ladybyte::core::concurrency {
	enum class ShutdownMode {
		Drain,
		CancelPending,
	};

	/// @brief Own worker threads. Keep the pool alive until its jobs return.
	class LADYBYTE_CORE_API ThreadPool final : public Executor {
		using Queue = std::deque<Job>;
		mutable std::mutex		 mutex;
		std::mutex				 joinMutex;
		std::condition_variable	 available, idle;
		std::unique_ptr<Queue>	 jobs;
		std::vector<std::thread> workers;
		Size					 active{};
		bool					 stopped{};

		void work();

	  public:
		/// @brief Request workers. Zero selects one worker on supported
		/// threads.
		/// @details When unavailable, workerCount() is zero and work is
		/// rejected.
		explicit ThreadPool(Size workers);
		~ThreadPool() override;

		Result<void> execute(Job job) override;

		template<typename F>
		auto submit(F &&function)
			-> Result<Task<std::invoke_result_t<std::decay_t<F> &>>> {
			using Value = std::invoke_result_t<std::decay_t<F> &>;
			try {
				std::packaged_task<Value()> task(std::forward<F>(function));
				Task<Value>					result(task.get_future());
				auto accepted = execute(Job(std::move(task)));
				if (!accepted)
					return std::unexpected(accepted.error());
				return result;
			} catch (const std::bad_alloc &) {
				return std::unexpected(Error::NoMemory);
			}
		}

		/// @brief Wait until there are no queued or executing jobs.
		/// @details A worker of this pool cannot wait for itself to become
		/// idle.
		void waitIdle();

		/// @brief Reject future work and finish or discard pending jobs.
		/// @details Called from a worker, this requests shutdown without
		/// joining.
		void shutdown(ShutdownMode mode = ShutdownMode::Drain);

		[[nodiscard]] Size workerCount() const noexcept;
		[[nodiscard]] Size pendingCount() const;
		[[nodiscard]] Size activeCount() const;
	};
} // namespace ladybyte::core::concurrency
