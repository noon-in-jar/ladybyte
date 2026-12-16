#include <ladybyte/core/diagnostics/emergency.h>
#include <ladybyte/core/types.h>

#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

namespace ladybyte::core::diagnostics {
	void emergencyWrite(std::string_view message) noexcept {
		while (!message.empty()) {
			const auto chunk = static_cast<unsigned>(message.size() > 4096 ? 4096 : message.size());
#ifdef _WIN32
			const auto written = ::_write(2, message.data(), chunk);
#else
			const auto written = ::write(STDERR_FILENO, message.data(), chunk);
#endif
			if (written <= 0) {
				return;
			}
			message.remove_prefix(static_cast<Size>(written));
		}
	}
}  // namespace ladybyte::core::diagnostics
