#include <ladybyte/core/memory.h>
#include <string_view>
using namespace ladybyte::core::memory;
int main(int argc, char **argv) {
	if (argc != 2)
		return 2;
	System			 s;
	Pool			 pool(s, 16, 2);
	Arena			 arena(s, 1024);
	std::string_view mode = argv[1];
	if (mode == "reset") {
		auto p = static_cast<volatile char *>(arena.allocate(16));
		arena.reset();
		p[0] = 1;
	} else {
		auto p = static_cast<volatile char *>(pool.allocate(16));
		if (mode == "overflow")
			p[16] = 1;
		else {
			pool.deallocate(const_cast<char *>(p), 16);
			p[0] = 1;
		}
	}
}
