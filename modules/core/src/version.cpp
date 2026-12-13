#include "ladybyte_version.h"
#include <charconv>
#include <climits>
#include <ladybyte/core/version.h>

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

namespace ladybyte::core {
	namespace {
		constexpr std::string_view platform() {
#if defined(__EMSCRIPTEN__)
			return "Web";
#elif defined(_WIN32)
			return "Windows";
#elif defined(__ANDROID__)
			return "Android";
#elif defined(__linux__)
			return "Linux";
#elif defined(__APPLE__) && TARGET_OS_IOS
			return "iOS";
#elif defined(__APPLE__) && TARGET_OS_OSX
			return "macOS";
#elif defined(__FreeBSD__)
			return "FreeBSD";
#else
			return "Unknown";
#endif
		}

		constexpr std::string_view architecture() {
#if defined(__wasm64__)
			return "wasm64";
#elif defined(__wasm32__)
			return "wasm32";
#elif defined(__aarch64__) || defined(_M_ARM64) || defined(_M_ARM64EC)
			return "arm64";
#elif defined(__arm__) || defined(_M_ARM)
			return "arm";
#elif defined(__x86_64__) || defined(_M_X64)
			return "x86_64";
#elif defined(__i386__) || defined(_M_IX86)
			return "x86";
#elif defined(__riscv)
			return "riscv";
#else
			return "Unknown";
#endif
		}

	} // namespace

	const char *version() noexcept {
		return LADYBYTE_BUILD_VERSION;
	}

	Version semanticVersion() noexcept {
		constexpr std::string_view text = LADYBYTE_BUILD_VERSION;
		const auto *end = text.data() + text.size();
		Version result;

		auto [majorEnd, majorError] =
			std::from_chars(text.data(), end, result.major);
		if (majorError != std::errc{} || majorEnd == end || *majorEnd != '.')
			return {};

		auto [minorEnd, minorError] =
			std::from_chars(majorEnd + 1, end, result.minor);
		if (minorError != std::errc{} || minorEnd == end || *minorEnd != '.')
			return {};

		auto [patchEnd, patchError] =
			std::from_chars(minorEnd + 1, end, result.patch);
		if (patchError != std::errc{} ||
			(patchEnd != end && *patchEnd != '-' && *patchEnd != '+'))
			return {};

		return result;
	}

	BuildInfo buildInfo() noexcept {
		return {platform(), architecture(), LADYBYTE_COMPILER,
				LADYBYTE_COMPILER_VERSION, sizeof(void *) * CHAR_BIT,
				isDebugBuild()};
	}

	bool isDebugBuild() noexcept {
#ifdef NDEBUG
		return false;
#else
		return true;
#endif
	}

	bool isReleaseBuild() noexcept {
		return !isDebugBuild();
	}
} // namespace ladybyte::core
