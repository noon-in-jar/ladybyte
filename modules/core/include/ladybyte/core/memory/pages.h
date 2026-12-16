/// @file
/// @brief Virtual memory capabilities and platform page operations.
#pragma once
#include <ladybyte/core/memory/primitives.h>

namespace ladybyte::core::memory {
	/// @brief Platform page sizes and supported virtual memory operations.
	struct PageInfo {
		/// @brief Page size in bytes, or zero if unavailable.
		Size pageSize;
		/// @brief Reservation granularity in bytes.
		Size granularity;
		/// @brief Independent regions can be reserved.
		bool reservation;
		/// @brief Reserved pages can be made accessible.
		bool commitment;
		/// @brief Pages can be disabled and discard requested.
		bool decommitment;
		/// @brief Page access permissions can be changed.
		bool protection;
	};

	/// @brief Query page sizes and virtual memory capabilities.
	/// @return Platform capabilities. WebAssembly reports no independent page
	/// operations.
	PageInfo pageInfo() noexcept;
	/// @brief Requested page permissions.
	enum class Access {
		/// @brief Deny access.
		NoAccess,
		/// @brief Allow reads only.
		Read,
		/// @brief Allow reads and writes.
		ReadWrite,
		// Transitional spellings.
		none = NoAccess,
		read = Read,
		readWrite = ReadWrite,
	};

	/// @brief Own one contiguous virtual memory reservation.
	/// @note Synchronize operations and access to the mapping externally. Check
	/// pageInfo() before use.
	/// @warning Reservation alone does not permit reading or writing.
	class Pages {
		void* base{};
		Size length{};
		bool valid(Size, Size) const noexcept;

	public:
		/// @brief Create an empty reservation owner.
		Pages() = default;
		/// @brief Copy construction is disabled for exclusive mapping
		/// ownership.
		Pages(const Pages&) = delete;
		/// @brief Copy assignment is disabled for exclusive mapping ownership.
		Pages& operator=(const Pages&) = delete;

		/// @brief Attempt to release any remaining mapping.
		~Pages() {
			release();
		}

		/// @brief Reserve a region with access disabled.
		/// @param[in] bytes Nonzero multiple of the platform page size.
		/// @return True on success. Fails if already reserved, unsupported or
		/// unavailable.
		bool reserve(Size bytes) noexcept;
		/// @brief Commit reserved pages for use.
		/// @param[in] offset Page-aligned byte offset from the reservation
		/// base.
		/// @param[in] bytes Nonzero page multiple in bytes within the
		/// reservation.
		/// @return True on success. Invalid ranges and unsupported operations
		/// return false.
		/// @note POSIX enables read/write access on demand. Physical residency
		/// is not guaranteed.
		bool commit(Size offset, Size bytes) noexcept;
		/// @brief Disable access and request discard of the page contents.
		/// @param[in] offset Page-aligned byte offset from the reservation
		/// base.
		/// @param[in] bytes Nonzero page multiple in bytes within the
		/// reservation.
		/// @return True on success. Invalid ranges and unsupported operations
		/// return false.
		/// @note On POSIX a failed discard may leave access disabled.
		/// Recommitted contents are platform-dependent.
		bool decommit(Size offset, Size bytes) noexcept;
		/// @brief Change permissions on a committed range.
		/// @param[in] offset Page-aligned byte offset from the reservation
		/// base.
		/// @param[in] bytes Nonzero page multiple in bytes within the
		/// reservation.
		/// @param[in] access New page permissions.
		/// @return True on success. Invalid ranges and unsupported operations
		/// return false.
		/// @note Permissions apply to all threads accessing these pages.
		bool protect(Size offset, Size bytes, Access access) noexcept;
		/// @brief Release the complete reservation and invalidate its
		/// addresses.
		/// @return True if released or already empty. Failure retains
		/// ownership.
		bool release() noexcept;

		/// @brief Inspect the reservation base.
		/// @return A borrowed address until release, or null when empty. Access
		/// depends on commit and protection.
		void* data() const noexcept {
			return base;
		}

		/// @brief Inspect the reservation extent.
		/// @return Reserved bytes, or zero when empty.
		Size size() const noexcept {
			return length;
		}
	};
}  // namespace ladybyte::core::memory
