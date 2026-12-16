/// @file
/// @brief Run cleanup when leaving a scope.
#pragma once

#include <functional>
#include <utility>

namespace ladybyte::core {
	/// @brief Invoke a cleanup callable once unless released. Cleanup must not
	/// throw.
	template <typename F>
	class ScopeExit {
		F function;
		bool armed{true};

	public:
		explicit ScopeExit(F function)
		    : function(std::move_if_noexcept(function)) {}

		ScopeExit(const ScopeExit&) = delete;
		ScopeExit& operator=(const ScopeExit&) = delete;

		~ScopeExit() noexcept {
			if (armed) {
				std::invoke(function);
			}
		}

		void release() noexcept {
			armed = false;
		}
	};
}  // namespace ladybyte::core
