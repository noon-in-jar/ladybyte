/// @file
/// @brief Memory contexts, budget policies and diagnostics.
#pragma once
#include <ladybyte/core/time/clock.h>
#include <ladybyte/core/types.h>
#include <ladybyte/core/config.h>
#include <array>
#include <chrono>
#include <ladybyte/core/memory/allocator.h>
#include <memory>
#include <span>
#include <thread>
namespace ladybyte::core::memory {
	/// @brief Accounting categories within a context.
	enum class Tag : unsigned {
		/// @brief Core infrastructure.
		Core,
		/// @brief Host-side rendering data.
		Renderer,
		/// @brief User interface storage.
		UI,
		/// @brief Audio data.
		Audio,
		/// @brief Physics simulation data.
		Physics,
		/// @brief Network buffers and state.
		Networking,
		/// @brief Scripting runtime storage.
		Scripting,
		/// @brief Loaded asset data.
		Assets,
		/// @brief Editor tools.
		Editor,
		/// @brief First application-defined tag. Values through 63 are
		/// available.
		Custom,
	};

	/// @brief Reason for a synchronous reporter callback.
	enum class Event {
		/// @brief A profiled allocation succeeded.
		Allocated,
		/// @brief A profiled block is being released.
		Freed,
		/// @brief Allocation failed or was deliberately rejected.
		Failed,
		/// @brief Successful allocation exceeded the soft byte limit.
		SoftLimit,
		/// @brief The hard byte limit prevented allocation.
		HardLimit,
		/// @brief No matching pointer was found.
		InvalidFree,
		/// @brief A retained record shows an earlier release.
		DoubleFree,
		/// @brief A different channel in this context owns the block.
		WrongAllocator,
		/// @brief The release violates thread affinity.
		WrongThread,
		/// @brief Release size differs from the original request.
		SizeMismatch,
		/// @brief Release alignment differs from the original request.
		AlignmentMismatch,
		/// @brief The leading guard was damaged.
		Underflow,
		/// @brief The trailing guard was damaged.
		Overflow,
		/// @brief A block remained live at shutdown.
		Leak,
		// Transitional spellings.
		allocated = Allocated,
		freed = Freed,
		failed = Failed,
		softLimit = SoftLimit,
		hardLimit = HardLimit,
		invalidFree = InvalidFree,
		doubleFree = DoubleFree,
		wrongAllocator = WrongAllocator,
		wrongThread = WrongThread,
		sizeMismatch = SizeMismatch,
		alignmentMismatch = AlignmentMismatch,
		underflow = Underflow,
		overflow = Overflow,
		leak = Leak,
	};

	/// @brief Response after reporting an allocation failure.
	enum class Failure {
		/// @brief Return null from the raw API. PMR allocation throws.
		ReturnNull,
		/// @brief Call std::terminate after reporting.
		Terminate,
		// Transitional spellings.
		returnNull = ReturnNull,
		terminate = Terminate,
	};

	/// @brief Allocation metadata copied to snapshots or supplied to a
	/// reporter.
	/// @warning A record does not extend the lifetime of the block.
	struct Allocation {
		/// @brief Reported address, possibly null on failure.
		void *pointer{};
		/// @brief Requested bytes.
		Size size{};
		/// @brief Requested alignment in bytes.
		Size alignment{};
		/// @brief Channel category.
		Tag tag{};
		/// @brief Successful allocation sequence within this context, or zero
		/// when absent.
		u64 id{};
		/// @brief Requesting thread when recorded.
		std::thread::id thread{};
		/// @brief Request location when tracking is enabled.
		Source source{};
#if LADYBYTE_MEMORY_STACKTRACE
		/// @brief Optional native return addresses. Unused entries are null.
		/// Requires LADYBYTE_MEMORY_STACKTRACE.
		std::array<void *, 16> trace{};
#endif
	};
	/// @brief Synchronous callback receiving the event, borrowed record and
	/// Config::user.
	/// @warning Runs under the context lock. Do not reenter the context, retain
	/// the record reference or allocate while handling failures.
	using Reporter = void (*)(Event, const Allocation &, void *) noexcept;
	/// @brief Context initialization options. Optional features also require
	/// their build switches.
	struct Config {
		/// @brief Nonzero maximum simultaneous live allocations.
		Size capacity = 1024;
		/// @brief Maximum released blocks retained before eviction.
		Size quarantine = 0;
		/// @brief Check both edges of each block on release.
		bool guards = true;
		/// @brief Write diagnostic allocation and release patterns.
		bool fill = true;
		/// @brief Capture allocation source locations.
		bool tracking = true;
		/// @brief Record lifetimes, thread statistics and allocation events.
		bool profiling = true;
		/// @brief Collect native return addresses when available.
		bool stackTrace = false;
		/// @brief Permit release from a different thread.
		bool crossThread = true;
		/// @brief Allocation failure policy.
		Failure failure{};
		/// @brief Optional synchronous event callback.
		Reporter report{};
		/// @brief Opaque callback state borrowed through shutdown.
		void *user{};
	};
	/// @brief Per-category statistics and durations for profiled releases.
	struct Profile {
		/// @brief Channel storage counters.
		Stats usage{};
		/// @brief Sum of completed allocation lifetimes.
		time::Nanoseconds totalLifetime{};
		/// @brief Longest completed lifetime, or zero if none.
		time::Nanoseconds longestLifetime{};
	};
	class Context;
	/// @brief Context-owned allocator for one tag, serialized by its context.
	/// @note Obtain through Context::bind(). The context must outlive every
	/// user of this channel.
	class Channel final : public Allocator {
		friend class Context;
		Channel()							  = default;
		Channel(const Channel &)			  = delete;
		Channel	  &operator=(const Channel &) = delete;
		Context	  *context{};
		Allocator *parent{};
		Tag		   tag{};
		Profile	   profile;
		Size	   soft = SIZE_MAX, hard = SIZE_MAX;

	  public:
		/// @copydoc Allocator::tryAllocate
		void *tryAllocate(Size bytes, Size alignment = DefaultAlignment,
						  Source source = Source::current()) noexcept override;
		/// @copydoc Allocator::release
		bool release(void *p, Size bytes,
					 Size alignment = DefaultAlignment) noexcept override;
		/// @copydoc Allocator::stats
		Stats stats() const override;
		/// @copydoc Allocator::capabilities
		Capabilities capabilities() const override {
			return {Order::Arbitrary, false, true};
		}
	};

	/// @brief Own independent channels, accounting records and a default system
	/// allocator.
	/// @note Operations are serialized. Stop workers and destroy client objects
	/// before teardown. Borrowed upstream allocators must outlive the context.
	class Context final {
		friend class Channel;
		struct Entry;
		/// @cond INTERNAL
		struct ThreadData {
			std::thread::id thread;
			Stats			usage;
		};
		/// @endcond
		Config						  config;
		System						  system;
		mutable std::mutex			  mutex;
		std::array<Channel, 64>		  channels{};
		std::unique_ptr<Entry[]>	  entries;
		std::unique_ptr<ThreadData[]> threads;
		Size		  threadCount{}, held{}, next{}, remaining = SIZE_MAX;
		u64 sequence{}, retired{};
		Stats		  usage;
		bool		  closed{};
		Channel		 &channel(Tag);
		void		  report(Event, const Allocation &) const noexcept;
		void		  discard(Entry &) noexcept;
		void		  drainOne() noexcept;
		void		 *allocate(Channel &, Size, Size, Source) noexcept;
		bool		  free(Channel &, void *, Size, Size) noexcept;

	  public:
		/// @brief Initialize channels and preallocate bookkeeping storage.
		/// @param[in] options Configuration copied into the context.
		/// @throws std::invalid_argument If capacity is zero.
		/// @throws std::bad_alloc If bookkeeping storage cannot be allocated.
		explicit Context(Config options = {});
		/// @brief Shut down the context and release its bookkeeping storage.
		~Context();
		/// @brief Look up a channel and optionally choose its backend before
		/// first use.
		/// @param[in] tag Category value from 0 through 63.
		/// @param[in] upstream Borrowed arbitrary-order resource, or null to
		/// retain the current backend.
		/// @return The channel owned by this context.
		/// @throws std::out_of_range For an invalid tag.
		/// @throws std::invalid_argument For another channel, an ordered
		/// backend or a backend change after successful use.
		/// @warning Keep upstream dependencies acyclic.
		Channel &bind(Tag tag, Allocator *upstream = nullptr);
		/// @brief Configure limits on live requested bytes for a channel.
		/// @param[in] tag Category value from 0 through 63.
		/// @param[in] soft Emit a notification above this byte count.
		/// @param[in] hard Reject allocations that would exceed this byte
		/// count.
		/// @throws std::logic_error If budget support is disabled.
		/// @throws std::out_of_range For an invalid tag when budgets are
		/// enabled.
		void limits(Tag tag, Size soft, Size hard);
		/// @brief Inject persistent allocation failure across all channels.
		/// @param[in] successes Remaining successful requests before failure.
		/// Use SIZE_MAX to disable injection.
		void failAfter(Size successes);
		/// @brief Read aggregate memory usage.
		/// @return A copy of the counters across all channels.
		Stats stats() const;
		/// @brief Inspect one category.
		/// @param[in] tag Category value from 0 through 63.
		/// @return A copy of its usage and lifetime statistics.
		/// @throws std::out_of_range For an invalid tag.
		Profile profile(Tag tag) const;
		/// @brief Read counters attributed to the allocating thread.
		/// @param[in] id Thread identifier, defaulting to the caller.
		/// @return Recorded counters or zeros if profiling is off or the ID was
		/// not recorded.
		/// @note At most Config::capacity distinct thread IDs are recorded. IDs
		/// can be reused.
		Stats
		threadStats(std::thread::id id = std::this_thread::get_id()) const;
		/// @brief Mark the latest successful allocation.
		/// @return A context-local sequence number for snapshot(), initially
		/// zero.
		u64 checkpoint() const;

		/// @brief Copy live allocation records newer than a checkpoint.
		/// @param[out] out Destination for as many matching records as fit. May
		/// be empty.
		/// @param[in] since Exclusive sequence threshold from this context, or
		/// zero for all live blocks.
		/// @return Total matches, including records that did not fit.
		Size snapshot(std::span<Allocation> out, u64 since = 0) const;

		/// @brief Stop allocations, report leaks and reclaim all remaining
		/// storage.
		/// @return Live block count at shutdown, or zero if already closed.
		/// @warning Destroy client objects first. Shutdown invalidates
		/// outstanding pointers without calling user destructors.
		Size shutdown() noexcept;
	};
} // namespace ladybyte::core::memory
