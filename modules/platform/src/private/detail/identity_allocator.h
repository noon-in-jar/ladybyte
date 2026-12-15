#pragma once

#include <atomic>
#include <ladybyte/platform/identity.h>
#include <limits>

namespace ladybyte::platform::detail {
	// Saturate at the maximum issued value. Zero from this private primitive
	// signals exhaustion and is never returned by allocateIdentity.
	class IdentityCounter {
		std::atomic<core::u64> last_;

	  public:
		explicit constexpr IdentityCounter(core::u64 last = 0) noexcept :
			last_(last) {
		}

		[[nodiscard]] core::u64 tryAllocate() noexcept {
			auto last = last_.load(std::memory_order_relaxed);
			while (last != std::numeric_limits<core::u64>::max()) {
				if (last_.compare_exchange_weak(last, last + 1,
												std::memory_order_relaxed))
					return last + 1;
			}
			return 0;
		}
	};

	template<typename Id>
	[[nodiscard]] Id allocateIdentity() noexcept;
} // namespace ladybyte::platform::detail
