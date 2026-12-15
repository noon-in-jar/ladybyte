#include <catch2/catch_test_macros.hpp>
#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif
#include <ladybyte/platform.h>

using namespace ladybyte::platform;

TEST_CASE("Platform capability snapshots handle unsupported and invalid values",
		  "[platform][capabilities]") {
	constexpr PlatformCapabilitySnapshot snapshot;
	constexpr auto invalid = static_cast<PlatformCapability>(65535);
	static_assert(!snapshot.supports(PlatformCapability::MultipleWindows));
	static_assert(!snapshot.fully_supports(PlatformCapability::Count));
	static_assert(snapshot.get(invalid).support ==
				  CapabilitySupport::Unsupported);
	static_assert(snapshot.get(invalid).requirements ==
				  CapabilityRequirement::None);

	auto requirements = CapabilityRequirement::Permission |
						CapabilityRequirement::UserActivation;
	requirements |= CapabilityRequirement::Foreground;
	REQUIRE((requirements & CapabilityRequirement::Permission) ==
			CapabilityRequirement::Permission);
	REQUIRE((requirements & CapabilityRequirement::SecureContext) ==
			CapabilityRequirement::None);
	requirements &= CapabilityRequirement::Foreground;
	REQUIRE(requirements == CapabilityRequirement::Foreground);
}

TEST_CASE("Context reports platform capabilities independently of windows",
		  "[platform][capabilities]") {
	using C = PlatformCapability;
	Context context;
	REQUIRE(context.is_initialized());
	const auto initial	= context.get_capabilities();
	const auto compiled = Context::compiled_capabilities();
	const auto displays = context.enumerateDisplays();
	if (context.supports(C::MonitorEnumeration))
		CHECK(displays.status == DisplayEnumerationStatus::Succeeded);
	else
		CHECK(displays.status == DisplayEnumerationStatus::Unsupported);
	if (context.supports(C::MonitorHotplug)) {
		CHECK(context.supportsEvent(EventType::DisplayConnected));
		CHECK(context.supportsEvent(EventType::DisplayDisconnected));
		CHECK(context.supportsEvent(EventType::DisplayConfigurationChanged));
	}
	REQUIRE_FALSE(context.supports(C::Count));
	REQUIRE_FALSE(context.supports(C::Camera));

#if defined(LADYBYTE_HAS_WINDOWING) && defined(__APPLE__)
	REQUIRE(compiled.supports(C::HighDPI));
	REQUIRE(context.supports(C::HighDPI));
	REQUIRE(context.supports(C::WindowResizing));
	REQUIRE_FALSE(context.fully_supports(C::WindowResizing));
#if TARGET_OS_OSX
	REQUIRE(context.fully_supports(C::WindowTransparency));
	REQUIRE_FALSE(context.supports(C::WindowOpacity));
#endif
#elif defined(LADYBYTE_HAS_WINDOWING) && defined(_WIN32)
	REQUIRE(compiled.fully_supports(C::MultipleWindows));
	REQUIRE(context.fully_supports(C::MultipleWindows));
	REQUIRE(context.supports(C::RawMouseInput));
	REQUIRE_FALSE(context.fully_supports(C::RawMouseInput));
	REQUIRE(context.get_capability(C::RawMouseInput).requirements ==
			CapabilityRequirement::Foreground);
#elif !defined(LADYBYTE_HAS_WINDOWING)
	REQUIRE_FALSE(compiled.supports(C::MultipleWindows));
	REQUIRE_FALSE(context.supports(C::MultipleWindows));
#endif

	Context duplicate;
	REQUIRE_FALSE(duplicate.is_initialized());
	REQUIRE_FALSE(duplicate.supports(C::HighDPI));
	Window first{context}, second{context};
	REQUIRE(first.open({.backend = WindowBackend::Headless}));
	REQUIRE(second.open({.backend = WindowBackend::Headless}));

	for (std::uint16_t index = 0; index < static_cast<std::uint16_t>(C::Count);
		 ++index) {
		const auto capability = static_cast<C>(index);
		const auto info		  = context.get_capability(capability);
		CHECK(info.support == initial.get(capability).support);
		CHECK(info.requirements == initial.get(capability).requirements);
		CHECK(context.supports(capability) ==
			  (info.support != CapabilitySupport::Unsupported));
		CHECK(context.fully_supports(capability) ==
			  (info.support == CapabilitySupport::Supported));
		CHECK((!context.supports(capability) || compiled.supports(capability)));
	}
}

TEST_CASE("Platform capability snapshots survive their context",
		  "[platform][capabilities]") {
	using C				= PlatformCapability;
	const auto snapshot = [] {
		Context context;
		REQUIRE(context.is_initialized());
		return context.get_capabilities();
	}();
	REQUIRE(snapshot.get(C::Count).support == CapabilitySupport::Unsupported);
#if defined(LADYBYTE_HAS_WINDOWING) && defined(__APPLE__)
	REQUIRE(snapshot.supports(C::HighDPI));
#endif
}
