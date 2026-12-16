#include <ladybyte/core/assert.h>
#include <ladybyte/core/diagnostics/emergency.h>

#include <atomic>
#include <charconv>
#include <cstdlib>

namespace ladybyte::core::diagnostics {
	namespace {
		[[noreturn]] void report(const AssertionInfo& info) noexcept {
			emergencyWrite(info.expression.empty() ? "Ladybyte panic"
			                                       : "Ladybyte assertion failed");
			if (!info.expression.empty()) {
				emergencyWrite(": ");
				emergencyWrite(info.expression);
			}
			if (!info.message.empty()) {
				emergencyWrite(": ");
				emergencyWrite(info.message);
			}
			emergencyWrite("\n");
			emergencyWrite(info.source.file_name());
			emergencyWrite(":");
			char line[16];
			auto end = std::to_chars(line, line + sizeof(line), info.source.line()).ptr;
			emergencyWrite({line, end});
			emergencyWrite("\n");
			std::abort();
		}

		constinit std::atomic<AssertionHandler> handler{report};
	}  // namespace

	void setAssertionHandler(AssertionHandler value) noexcept {
		handler.store(value ? value : report);
	}

	AssertionHandler assertionHandler() noexcept {
		return handler.load();
	}

	void detail::assertionFailed(const AssertionInfo& info) noexcept {
		thread_local bool reporting = false;
		if (!reporting) {
			reporting = true;
			assertionHandler()(info);
		}
		std::abort();
	}

	void panic(std::string_view message, std::source_location source) noexcept {
		detail::assertionFailed({{}, message, source});
	}
}  // namespace ladybyte::core::diagnostics
