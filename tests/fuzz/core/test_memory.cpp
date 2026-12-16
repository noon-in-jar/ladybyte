#include <ladybyte/core/memory.h>

#include <cstdlib>
using namespace ladybyte::core::memory;

extern "C" int LLVMFuzzerTestOneInput(const unsigned char* data, Size size) {
	System s;
	Arena arena(s, 4096);
	Pool pool(s, 64, 16, 64);
	for (Size i = 0; i + 2 < size; i += 3) {
		Size n = data[i], a = Size{1} << (data[i + 1] % 9);
		Allocator& target =
		    data[i + 2] & 1 ? static_cast<Allocator&>(arena) : static_cast<Allocator&>(pool);
		if (auto p = target.tryAllocate(n, a)) {
			if (!aligned(p, a)) {
				std::abort();
			}
			memset(p, 42, n);
			if ((data[i + 2] & 2) && !target.release(p, n, a)) {
				std::abort();
			}
		}
		if (data[i + 2] & 4) {
			arena.reset();
			pool.reset();
		}
	}
	return 0;
}
