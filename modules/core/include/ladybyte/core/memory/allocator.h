/// @file
/// @brief Allocator contracts, usage counters and system storage.
#pragma once
#include <ladybyte/core/memory/primitives.h>

#include <algorithm>
#include <memory_resource>
#include <mutex>
#include <source_location>

namespace ladybyte::core::memory {
	/// @brief Source location recorded for a direct allocation request.
	using Source = std::source_location;

	/// @brief Snapshot of allocator counters. Byte counts describe allocator
	/// storage, not resident memory.
	struct Stats {
		/// @brief Live requested bytes.
		Size current{};
		/// @brief Largest observed live byte count.
		Size peak{};
		/// @brief Backing bytes held, including retained blocks.
		Size reserved{};
		/// @brief Backing bytes available to the allocator.
		Size committed{};
		/// @brief Number of live blocks.
		Size active{};
		/// @brief Cumulative successful allocations.
		Size allocations{};
		/// @brief Cumulative releases, including bulk reclamation.
		Size frees{};
		/// @brief Cumulative failed allocation requests.
		Size failed{};
		/// @brief Explicit bookkeeping bytes where measured.
		Size metadata{};
		/// @brief Padding, block slack and unreclaimed arena bytes.
		Size unused{};

		/// @brief Record one successful allocation and update the peak.
		/// @param[in] n Requested bytes that fit in the remaining counter
		/// range.
		void add(Size n) {
			current += n;
			peak = std::max(current, peak);
			++active;
			++allocations;
		}

		/// @brief Record release of one live block.
		/// @param[in] n Original requested byte count of the block.
		void remove(Size n) {
			current -= n;
			--active;
			++frees;
		}
	};
	/// @brief Individual release discipline.
	enum class Order {
		/// @brief Release live blocks in any order.
		Arbitrary,
		/// @brief Only a bulk reset recovers capacity.
		Linear,
		/// @brief Release the newest live allocation first.
		Lifo,
		// Transitional spellings.
		arbitrary = Arbitrary,
		linear = Linear,
		lifo = Lifo,
	};

	/// @brief Release, reset and synchronization guarantees of a resource.
	struct Capabilities {
		/// @brief Individual release discipline.
		Order order{};
		/// @brief Supports invalidating all allocations together.
		bool reset{};
		/// @brief Concurrent allocator operations are serialized.
		bool threadSafe{};
	};

	/// @brief PMR resource for raw storage with identity-based equality.
	/// @note The PMR allocate interface throws std::bad_alloc on allocation
	/// failure.
	/// @warning Destroy objects before releasing storage. Keep the allocator
	/// alive through the last release.
	class Allocator : public std::pmr::memory_resource {
	public:
		/// @brief Request raw storage without constructing objects.
		/// @param[in] bytes Requested size in bytes. A successful zero-size
		/// request still requires release.
		/// @param[in] alignment Nonzero power of two in bytes.
		/// @param[in] source Call site for optional tracking.
		/// @return An aligned block to release through this allocator, or null
		/// on failure.
		/// @note A context may be configured to terminate on failure.
		virtual void* tryAllocate(Size bytes,
		                          Size alignment = DefaultAlignment,
		                          Source source = Source::current()) noexcept = 0;
		/// @brief Return storage without invoking destructors.
		/// @param[in] p Live block from this allocator, or null for a no-op.
		/// @param[in] bytes Original requested byte count.
		/// @param[in] alignment Original alignment in bytes.
		/// @return True on success or null input. A validating resource can
		/// reject an invalid release.
		/// @warning Invalid releases through System can cause undefined
		/// behavior.
		virtual bool release(void* p, Size bytes, Size alignment = DefaultAlignment) noexcept = 0;
		/// @brief Read current usage counters.
		/// @return A copy of this resource’s statistics.
		virtual Stats stats() const = 0;
		/// @brief Inspect the allocator contract.
		/// @return Release order, reset support and synchronization guarantees.
		virtual Capabilities capabilities() const = 0;

		/// @brief Replace a raw block while preserving the common byte prefix.
		/// @param[in] p Live block from this allocator, or null for a new
		/// allocation.
		/// @param[in] oldSize Original requested bytes when p is non-null.
		/// @param[in] bytes New byte count. Zero requests release.
		/// @param[in] alignment Original alignment, also used for the
		/// replacement.
		/// @param[in] source Call site for the replacement allocation.
		/// @return The replacement, or null for zero size or failure. A failed
		/// nonzero request leaves the original live.
		/// @note Both blocks must fit simultaneously. Live stack blocks cannot
		/// be resized to a nonzero size.
		/// @warning Only use for data that can be relocated by copying bytes.
		void* resize(void* p,
		             Size oldSize,
		             Size bytes,
		             Size alignment = DefaultAlignment,
		             Source source = Source::current()) noexcept;

	private:
		void* do_allocate(Size n, Size a) override {
			if (auto p = tryAllocate(n, a)) {
				return p;
			}
			throw std::bad_alloc();
		}

		void do_deallocate(void* p, Size n, Size a) override {
			release(p, n, a);
		}

		bool do_is_equal(const memory_resource& other) const noexcept override {
			return this == &other;
		}
	};

	/// @brief Thread-safe allocator backed by the standard new/delete resource.
	/// @warning Release each block with its exact size and alignment before
	/// destroying the resource.
	class System final : public Allocator {
		mutable std::mutex mutex;
		Stats usage;

	public:
		/// @copydoc Allocator::tryAllocate
		void* tryAllocate(Size bytes,
		                  Size alignment = DefaultAlignment,
		                  Source source = Source::current()) noexcept override;
		/// @copydoc Allocator::release
		bool release(void* p, Size bytes, Size alignment = DefaultAlignment) noexcept override;

		/// @copydoc Allocator::stats
		Stats stats() const override {
			std::lock_guard lock(mutex);
			return usage;
		}

		/// @copydoc Allocator::capabilities
		Capabilities capabilities() const override {
			return {Order::Arbitrary, false, true};
		}
	};
}  // namespace ladybyte::core::memory
