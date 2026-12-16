#include <ladybyte/core/io/logging/logger.h>
#include <ladybyte/core/memory/context.h>

#include <cstdlib>
#include <exception>
#include <string_view>

int main(int argc, char** argv) {
	using namespace ladybyte::core;
	if (argc != 2) {
		return 1;
	}
	const std::string_view mode = argv[1];
	if (mode == "shutdown") {
		if (!io::logging::initializeLogging({.console = false})) {
			return 2;
		}
		io::logging::shutdownLogging();
	} else if (mode == "invalid-output") {
		if (io::logging::initializeLogging({.console = false, .file = "."})) {
			return 3;
		}
	}

	std::set_terminate([] {
		std::_Exit(0);
	});
	memory::Context context({.failure = memory::Failure::Terminate});
	context.failAfter(0);
	(void)context.bind(memory::Tag::Core).tryAllocate(16);
	return 4;
}
