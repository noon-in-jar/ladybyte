#include <ladybyte/core/memory/pages.h>
#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>
#elif !defined(__wasm__) && !defined(__EMSCRIPTEN__)
#define LB_POSIX
#include <sys/mman.h>
#include <unistd.h>
#endif
namespace ladybyte::core::memory {
	PageInfo pageInfo() noexcept {
#if defined(_WIN32)
		SYSTEM_INFO info{};
		GetSystemInfo(&info);
		return {info.dwPageSize,
				info.dwAllocationGranularity,
				true,
				true,
				true,
				true};
#elif defined(LB_POSIX)
		auto n = sysconf(_SC_PAGESIZE);
		if (n <= 0)
			return {};
		return {Size(n), Size(n), true, true, true, true};
#else
		return {65536, 65536, false, false, false, false};
#endif
	}
	bool Pages::valid(Size offset, Size n) const noexcept {
		auto page = pageInfo().pageSize;
		return base && page && n && offset <= length && n <= length - offset &&
			   offset % page == 0 && n % page == 0;
	}
	bool Pages::reserve(Size n) noexcept {
		auto info = pageInfo();
		if (base || !info.reservation || !n || n % info.pageSize)
			return false;
#ifdef _WIN32
		base = VirtualAlloc(nullptr, n, MEM_RESERVE, PAGE_NOACCESS);
#elif defined(LB_POSIX)
		base = mmap(nullptr, n, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
		if (base == MAP_FAILED)
			base = nullptr;
		else if (!base)
			munmap(base, n);
#endif
		if (base)
			length = n;
		return base != nullptr;
	}
	bool Pages::commit(Size offset, Size n) noexcept {
#ifdef _WIN32
		return valid(offset, n) &&
			   VirtualAlloc(static_cast<char *>(base) + offset, n, MEM_COMMIT,
							PAGE_READWRITE);
#else
		return protect(offset, n, Access::readWrite);
#endif
	}
	bool Pages::protect(Size offset, Size n, Access access) noexcept {
		if (!valid(offset, n))
			return false;
		auto p = static_cast<char *>(base) + offset;
#ifdef _WIN32
		DWORD previous;
		return VirtualProtect(p, n,
							  access == Access::none   ? PAGE_NOACCESS
							  : access == Access::read ? PAGE_READONLY
													   : PAGE_READWRITE,
							  &previous);
#elif defined(LB_POSIX)
		return mprotect(p, n,
						access == Access::none	 ? PROT_NONE
						: access == Access::read ? PROT_READ
												 : PROT_READ | PROT_WRITE) == 0;
#else
		return false;
#endif
	}
	bool Pages::decommit(Size offset, Size n) noexcept {
		if (!valid(offset, n))
			return false;
		auto p = static_cast<char *>(base) + offset;
#ifdef _WIN32
		return VirtualFree(p, n, MEM_DECOMMIT);
#elif defined(LB_POSIX)
		return protect(offset, n, Access::none) &&
			   madvise(p, n, MADV_DONTNEED) == 0;
#else
		return false;
#endif
	}
	bool Pages::release() noexcept {
		if (!base)
			return true;
#ifdef _WIN32
		if (!VirtualFree(base, 0, MEM_RELEASE))
			return false;
#elif defined(LB_POSIX)
		if (munmap(base, length))
			return false;
#endif
		base   = nullptr;
		length = 0;
		return true;
	}
} // namespace ladybyte::core::memory
