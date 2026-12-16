#include <ladybyte/core.h>

int main() {
	using namespace ladybyte::core::io::logging;
	if (!initializeLogging()) {
		return 1;
	}
	auto logger = getLogger();
	logger.info("Hello {}", 42);
	logger.flush();
	shutdownLogging();
	return logger ? 2 : 0;
}
