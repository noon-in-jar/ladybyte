#include "ladybyte_version.h"

#include <ladybyte/core/config.h>
#include <ladybyte/core/version.h>

#include <charconv>
#include <climits>

namespace ladybyte::core {
	namespace {
		constexpr std::string_view platform() {
#if LADYBYTE_PLATFORM_WEB
			return "Web";
#elif LADYBYTE_PLATFORM_WINDOWS
			return "Windows";
#elif LADYBYTE_PLATFORM_ANDROID
			return "Android";
#elif LADYBYTE_PLATFORM_LINUX
			return "Linux";
#elif LADYBYTE_PLATFORM_IOS
			return "iOS";
#elif LADYBYTE_PLATFORM_MACOS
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
#elif LADYBYTE_ARCH_WASM32
			return "wasm32";
#elif LADYBYTE_ARCH_ARM64
			return "arm64";
#elif defined(__arm__) || defined(_M_ARM)
			return "arm";
#elif LADYBYTE_ARCH_X64
			return "x86_64";
#elif defined(__i386__) || defined(_M_IX86)
			return "x86";
#elif defined(__riscv)
			return "riscv";
#else
			return "Unknown";
#endif
		}

	}  // namespace

	const char* version() noexcept {
		return LADYBYTE_BUILD_VERSION;
	}

	Version semanticVersion() noexcept {
		constexpr std::string_view text = LADYBYTE_BUILD_VERSION;
		const auto* end = text.data() + text.size();
		Version result;

		auto [majorEnd, majorError] = std::from_chars(text.data(), end, result.major);
		if (majorError != std::errc{} || majorEnd == end || *majorEnd != '.') {
			return {};
		}

		auto [minorEnd, minorError] = std::from_chars(majorEnd + 1, end, result.minor);
		if (minorError != std::errc{} || minorEnd == end || *minorEnd != '.') {
			return {};
		}

		auto [patchEnd, patchError] = std::from_chars(minorEnd + 1, end, result.patch);
		if (patchError != std::errc{} ||
		    (patchEnd != end && *patchEnd != '-' && *patchEnd != '+')) {
			return {};
		}

		return result;
	}

	BuildInfo buildInfo() noexcept {
		return {platform(),
		        architecture(),
		        LADYBYTE_COMPILER,
		        LADYBYTE_COMPILER_VERSION,
		        sizeof(void*) * CHAR_BIT,
		        isDebugBuild()};
	}

	bool isDebugBuild() noexcept {
		return LADYBYTE_DEBUG != 0;
	}

	bool isReleaseBuild() noexcept {
		return !isDebugBuild();
	}
}  // namespace ladybyte::core
