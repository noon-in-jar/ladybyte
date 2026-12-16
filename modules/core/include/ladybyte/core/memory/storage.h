/// @file
/// @brief Fixed-capacity storage and thread-local scratch space.
#pragma once
#include <ladybyte/core/memory/allocator.h>
#include <ladybyte/core/types.h>

namespace ladybyte::core::memory {
	/// @brief Linear storage with bulk reclamation and optional stack
	/// discipline.
	/// @note Synchronize all access externally. Individual linear releases
	/// invalidate blocks without recovering capacity.
	class Arena : public Allocator {
		struct Record;
		Allocator& upstream;
		Byte* storage;
		Size capacity, used{};
		Record* last{};
		Stats usage;
		bool lifo;
		void pop() noexcept;

	protected:
		/// @brief Select the release discipline for a derived resource.
		/// @param[in] parent Borrowed arbitrary-order allocator that must
		/// outlive this resource.
		/// @param[in] bytes Nonzero backing size including records, padding and
		/// red zones.
		/// @param[in] stack True to reclaim blocks in reverse order.
		/// @throws std::invalid_argument If the upstream requires ordered
		/// release.
		/// @throws std::bad_alloc If capacity is zero or storage cannot be
		/// obtained.
		Arena(Allocator& parent, Size bytes, bool stack);

	public:
		/// @brief Acquire one backing region for linear allocations.
		/// @param[in] parent Borrowed arbitrary-order allocator that must
		/// outlive this resource.
		/// @param[in] bytes Nonzero backing size including records, padding and
		/// red zones.
		/// @throws std::invalid_argument If the upstream requires ordered
		/// release.
		/// @throws std::bad_alloc If capacity is zero or storage cannot be
		/// obtained.
		Arena(Allocator& parent, Size bytes)
		    : Arena(parent, bytes, false) {}

		/// @brief Copy construction is disabled because backing storage has a
		/// single owner.
		Arena(const Arena&) = delete;
		/// @brief Copy assignment is disabled to preserve storage identity.
		Arena& operator=(const Arena&) = delete;
		/// @brief Invalidate outstanding blocks and release backing storage
		/// without destroying user objects.
		~Arena() override;
		/// @copydoc Allocator::tryAllocate
		void* tryAllocate(Size bytes,
		                  Size alignment = DefaultAlignment,
		                  Source source = Source::current()) noexcept override;
		/// @copydoc Allocator::release
		bool release(void* p, Size bytes, Size alignment = DefaultAlignment) noexcept override;

		/// @copydoc Allocator::stats
		Stats stats() const override {
			return usage;
		}

		/// @copydoc Allocator::capabilities
		Capabilities capabilities() const override {
			return {lifo ? Order::Lifo : Order::Linear, true, false};
		}

		/// @brief Restore full capacity and invalidate every outstanding block.
		/// @warning Destroy all objects before reset. No destructors run here.
		void reset() noexcept;
	};

	/// @brief Arena that only accepts release of the most recent live block.
	/// @note Use nested scopes and synchronize externally. Growing PMR
	/// containers can release out of order.
	class Stack final : public Arena {
	public:
		/// @brief Acquire storage for nested allocations.
		/// @param[in] parent Borrowed arbitrary-order allocator that must
		/// outlive this resource.
		/// @param[in] bytes Nonzero backing size including records, padding and
		/// red zones.
		/// @throws std::invalid_argument If the upstream requires ordered
		/// release.
		/// @throws std::bad_alloc If capacity is zero or storage cannot be
		/// obtained.
		Stack(Allocator& parent, Size bytes)
		    : Arena(parent, bytes, true) {}
	};

	/// @brief Arena for a single frame of transient data.
	/// @note Wait for every frame consumer before reclaiming storage.
	class Frame final : public Arena {
	public:
		using Arena::Arena;

		/// @brief Invalidate all frame allocations and restore capacity.
		/// @warning Destroy objects and containers before advancing the frame.
		void nextFrame() noexcept {
			reset();
		}
	};

	/// @brief Fixed number of reusable blocks with a common size and alignment.
	/// @note Synchronize externally. Oversized requests and requests exceeding
	/// the block alignment fail.
	class Pool final : public Allocator {
		struct Slot;
		Allocator& upstream;
		Byte* storage;
		Slot* slots;
		Size block, count, alignment, stride, head{};
		Stats usage;

	public:
		/// @brief Obtain block storage and a separate slot table.
		/// @param[in] parent Borrowed arbitrary-order allocator that must
		/// outlive this resource.
		/// @param[in] blockBytes Maximum nonzero payload size in bytes.
		/// @param[in] blocks Nonzero number of slots.
		/// @param[in] alignment Power-of-two block alignment in bytes, raised
		/// to at least DefaultAlignment.
		/// @throws std::invalid_argument For invalid alignment or ordered
		/// upstreams.
		/// @throws std::bad_alloc For zero sizes, size overflow or allocation
		/// failure.
		Pool(Allocator& parent, Size blockBytes, Size blocks, Size alignment = DefaultAlignment);
		/// @brief Copy construction is disabled because backing storage has a
		/// single owner.
		Pool(const Pool&) = delete;
		/// @brief Copy assignment is disabled to preserve storage identity.
		Pool& operator=(const Pool&) = delete;
		/// @brief Invalidate outstanding blocks and release backing storage
		/// without destroying user objects.
		~Pool() override;
		/// @copydoc Allocator::tryAllocate
		void* tryAllocate(Size bytes,
		                  Size alignment = DefaultAlignment,
		                  Source source = Source::current()) noexcept override;
		/// @copydoc Allocator::release
		bool release(void* p, Size bytes, Size alignment = DefaultAlignment) noexcept override;

		/// @copydoc Allocator::stats
		Stats stats() const override {
			return usage;
		}

		/// @copydoc Allocator::capabilities
		Capabilities capabilities() const override {
			return {Order::Arbitrary, true, false};
		}

		/// @brief Restore full capacity and invalidate every outstanding block.
		/// @warning Destroy all objects before reset. No destructors run here.
		void reset() noexcept;
	};

	/// @brief Access the calling thread’s one MiB scratch arena.
	/// @return A borrowed arena valid until thread exit.
	/// @warning Keep pointers on this thread. Coordinate resets with all nested
	/// users.
	/// @throws std::bad_alloc If initialization cannot allocate storage.
	Arena& scratch();
}  // namespace ladybyte::core::memory
