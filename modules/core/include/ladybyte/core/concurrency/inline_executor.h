#pragma once

#include <ladybyte/core/concurrency/executor.h>

namespace ladybyte::core::concurrency {
	/// @brief Run submitted work immediately on the calling thread.
	class InlineExecutor final : public Executor {
	public:
		Result<void> execute(Job job) override {
			if (!job) {
				return std::unexpected(Error::InvalidJob);
			}
			try {
				job();
			} catch (...) {
				return std::unexpected(Error::JobFailed);
			}
			return {};
		}
	};
}  // namespace ladybyte::core::concurrency
