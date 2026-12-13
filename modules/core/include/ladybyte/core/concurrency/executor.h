/// @file
/// @brief Common interface for submitting move-only work.
#pragma once

#include <functional>
#include <ladybyte/core/result.h>
#include <memory>
#include <type_traits>
#include <utility>

namespace ladybyte::core::concurrency {
#if defined(__cpp_lib_move_only_function)
	using Job = std::move_only_function<void()>;
#else
	// Support standard libraries that have yet to ship move_only_function.
	class Job {
		struct Target {
			virtual ~Target()  = default;
			virtual void run() = 0;
		};

		template<typename F>
		struct Callable final : Target {
			F function;

			explicit Callable(auto &&value) :
				function(std::forward<decltype(value)>(value)) {
			}

			void run() override {
				std::invoke(function);
			}
		};

		std::unique_ptr<Target> target;

	  public:
		Job() noexcept = default;
		Job(std::nullptr_t) noexcept {
		}
		Job(Job &&) noexcept			= default;
		Job &operator=(Job &&) noexcept = default;

		template<typename F>
			requires(!std::is_same_v<std::decay_t<F>, Job> &&
					 std::is_invocable_v<std::decay_t<F> &>)
		Job(F &&function) {
			using Type = std::decay_t<F>;
			if constexpr (std::is_pointer_v<Type> ||
						  std::is_same_v<Type, std::function<void()>>) {
				if (!function)
					return;
			}
			target =
				std::make_unique<Callable<Type>>(std::forward<F>(function));
		}

		explicit operator bool() const noexcept {
			return static_cast<bool>(target);
		}

		void operator()() {
			target->run();
		}
	};
#endif

	class Executor {
	  public:
		virtual ~Executor() = default;

		/// @brief Submit an owned job. Success means the executor accepted it.
		virtual Result<void> execute(Job job) = 0;
	};
} // namespace ladybyte::core::concurrency
