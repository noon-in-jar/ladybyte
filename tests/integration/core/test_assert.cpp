#if LADYBYTE_TEST_ASSERT_DEBUG
#undef NDEBUG
#elif !defined(NDEBUG)
#define NDEBUG
#endif

#ifdef _MSC_VER
#include <stdlib.h>
#endif

#include <ladybyte/core/assert.h>
#include <ladybyte/core/diagnostics/emergency.h>

using namespace ladybyte::core::diagnostics;

namespace {
	void report(const AssertionInfo& info) noexcept {
		if (info.source.line() == 0 ||
		    !std::string_view(info.source.file_name()).ends_with("test_assert.cpp")) {
			return;
		}

		emergencyWrite(info.expression);
		emergencyWrite("|");
		emergencyWrite(info.message);
	}
}  // namespace

int main(int argc, char** argv) {
#ifdef _MSC_VER
	_set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#endif
	if (argc != 2) {
		return 1;
	}

	const std::string_view mode = argv[1];
	const auto defaultHandler = assertionHandler();
	setAssertionHandler(report);
	if (assertionHandler() != report) {
		return 2;
	}

	if (mode == "panic") {
		panic("panic message");
	}
	if (mode == "verify") {
		LADYBYTE_VERIFY_MSG(false, "verification message");
	}
	if (mode == "assert") {
		LADYBYTE_ASSERT_MSG(false, "assertion message");
	}

	int evaluations = 0;
	LADYBYTE_ASSERT(++evaluations == 1);
	if (evaluations != LADYBYTE_TEST_ASSERT_DEBUG) {
		return 3;
	}
	LADYBYTE_VERIFY(++evaluations == LADYBYTE_TEST_ASSERT_DEBUG + 1);
	if (evaluations != LADYBYTE_TEST_ASSERT_DEBUG + 1) {
		return 4;
	}

	setAssertionHandler(nullptr);
	if (assertionHandler() != defaultHandler) {
		return 5;
	}

	if (mode == "default") {
		panic("default panic");
	}
	return 0;
}
