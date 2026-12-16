#pragma once

#include <ladybyte/core/concurrency/concurrent_queue.h>
#include <ladybyte/core/concurrency/executor.h>

#include <algorithm>
#include <limits>

namespace ladybyte::core::concurrency {
	/// @brief Accept work from producers and run it when the owner pumps.
	class ManualExecutor final : public Executor {
		ConcurrentQueue<Job> jobs;

	public:
		Result<void> execute(Job job) override {
			if (!job) {
				return std::unexpected(Error::InvalidJob);
			}
			try {
				jobs.push(std::move(job));
			} catch (const std::bad_alloc&) {
				return std::unexpected(Error::NoMemory);
			}
			return {};
		}

		/// @brief Execute one queued job. Job exceptions propagate to the
		/// caller.
		bool runOne() {
			auto job = jobs.tryPop();
			if (!job) {
				return false;
			}
			(*job)();
			return true;
		}

		/// @brief Execute up to maximum jobs pending when pumping begins.
		Size runPending(Size maximum = std::numeric_limits<Size>::max()) {
			const auto limit = std::min(maximum, pendingCount());
			Size count = 0;
			while (count < limit && runOne()) {
				++count;
			}
			return count;
		}

		[[nodiscard]] Size pendingCount() const {
			return jobs.size();
		}
	};
}  // namespace ladybyte::core::concurrency
