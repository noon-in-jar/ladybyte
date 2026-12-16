#include <ladybyte/core/memory.h>

#include <cstdio>
using namespace ladybyte::core::memory;

void run(const char* name, Allocator& a, Arena* reset = nullptr) {
	constexpr int rounds = 10000;
	void* batch[64];
	auto start = std::chrono::steady_clock::now();
	for (int i = 0; i < rounds; i++) {
		for (auto& p : batch) {
			p = a.allocate(32);
		}
		if (reset) {
			reset->reset();
		} else {
			for (int j = 63; j >= 0; --j) {
				a.deallocate(batch[j], 32);
			}
		}
	}
	auto ns =
	    std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - start).count();
	std::printf("%s %.2f ns/object\n", name, ns / (64 * rounds));
}

int main() {
	System s;
	Arena arena(s, 16 * KiB);
	Pool pool(s, 32, 64);
	Stack stack(s, 16 * KiB);
	run("system", s);
	run("arena reset", arena, &arena);
	run("pool", pool);
	run("stack", stack);
}
