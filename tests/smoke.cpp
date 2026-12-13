#include <catch2/catch_test_macros.hpp>
#include <ladybyte.h>
#include <string_view>

TEST_CASE("LadyByte builds with C++23 language support") {
#ifdef _MSVC_LANG
	STATIC_REQUIRE(_MSVC_LANG > 202002L);
#else
	STATIC_REQUIRE(__cplusplus > 202002L);
#endif
}

TEST_CASE("Core exposes a build version through the umbrella header") {
	const char *version = ladybyte::core::version();
	REQUIRE(version != nullptr);
	REQUIRE_FALSE(std::string_view(version).empty());
}

TEST_CASE("Core identifies the linked build") {
	auto build = ladybyte::core::buildInfo();
	REQUIRE_FALSE(build.compiler.empty());
	REQUIRE_FALSE(build.compilerVersion.empty());
	REQUIRE(build.pointerBits == sizeof(void *) * 8);
#if defined(__EMSCRIPTEN__)
	REQUIRE(build.platform == "Web");
#elif defined(_WIN32)
	REQUIRE(build.platform == "Windows");
#elif defined(__ANDROID__)
	REQUIRE(build.platform == "Android");
#elif defined(__linux__)
	REQUIRE(build.platform == "Linux");
#elif defined(__APPLE__)
	REQUIRE((build.platform == "macOS" || build.platform == "iOS"));
#endif
#if defined(__aarch64__) || defined(_M_ARM64)
	REQUIRE(build.architecture == "arm64");
#elif defined(__x86_64__) || defined(_M_X64)
	REQUIRE(build.architecture == "x86_64");
#endif
}

TEST_CASE("Core reports CPU and memory resources") {
	auto cpu	= ladybyte::core::cpuInfo();
	auto memory = ladybyte::core::memoryInfo();
#if defined(_WIN32) || defined(__APPLE__) || defined(__linux__)
	REQUIRE(cpu.logicalCores.value_or(0) > 0);
	REQUIRE(memory.totalBytes.value_or(0) > 0);
#endif
#if defined(_WIN32) || defined(__APPLE__)
	REQUIRE(cpu.physicalCores.value_or(0) > 0);
	REQUIRE(memory.availableBytes.has_value());
#endif
	if (cpu.name)
		REQUIRE_FALSE(cpu.name->empty());
	if (memory.availableBytes && memory.totalBytes)
		REQUIRE(*memory.availableBytes <= *memory.totalBytes);
}

TEST_CASE("Core queries storage for a specific filesystem") {
	auto space = ladybyte::core::storageInfo();
#ifdef __EMSCRIPTEN__
	REQUIRE_FALSE(space.has_value());
#else
	REQUIRE(space.has_value());
	REQUIRE(space->capacity > 0);
	REQUIRE(space->available <= space->free);
	REQUIRE(space->free <= space->capacity);
	REQUIRE_FALSE(
		ladybyte::core::storageInfo("./ladybyte-missing-volume-test/child")
			.has_value());
#endif
}
