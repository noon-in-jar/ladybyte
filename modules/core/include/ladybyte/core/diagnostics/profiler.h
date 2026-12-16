/// @file
/// @brief Synchronous delivery of timed scope events.
#pragma once

#include <ladybyte/core/config.h>
#include <ladybyte/core/export.h>
#include <ladybyte/core/time/clock.h>

#include <string_view>
#include <thread>

namespace ladybyte::core::diagnostics {
	struct ProfileEvent {
		std::string_view name;
		time::TimePoint start;
		time::Nanoseconds duration;
		std::thread::id thread;
	};

	using ProfileSink = void (*)(const ProfileEvent&, void*) noexcept;

	/// @brief Set the sink and its context. Pass null to disable reporting.
	/// @details Callbacks run on the scope's thread. An in-flight callback can
	/// still use the previous context, which must remain valid until it
	/// returns.
	LADYBYTE_CORE_API void setProfileSink(ProfileSink sink, void* context = nullptr) noexcept;
	[[nodiscard]] LADYBYTE_CORE_API bool profilingEnabled() noexcept;

	class LADYBYTE_CORE_API ProfileScope {
		std::string_view name;
		time::TimePoint start{};
		bool active{};

	public:
		/// @brief Time this scope. The name must remain valid through
		/// destruction.
		explicit ProfileScope(std::string_view name) noexcept;
		~ProfileScope() noexcept;

		ProfileScope(const ProfileScope&) = delete;
		ProfileScope& operator=(const ProfileScope&) = delete;
	};
}  // namespace ladybyte::core::diagnostics

#define LADYBYTE_DETAIL_PROFILE_JOIN_IMPL(first, second) first##second
#define LADYBYTE_DETAIL_PROFILE_JOIN(first, second) LADYBYTE_DETAIL_PROFILE_JOIN_IMPL(first, second)

#if LADYBYTE_ENABLE_PROFILING
#define LADYBYTE_PROFILE_SCOPE(name)                                                               \
	[[maybe_unused]] ::ladybyte::core::diagnostics::ProfileScope LADYBYTE_DETAIL_PROFILE_JOIN(     \
	    ladybyteProfileScope, __COUNTER__) {                                                       \
		name                                                                                       \
	}
#define LADYBYTE_PROFILE_FUNCTION() LADYBYTE_PROFILE_SCOPE(__func__)
#else
#define LADYBYTE_PROFILE_SCOPE(name) ((void)0)
#define LADYBYTE_PROFILE_FUNCTION()  ((void)0)
#endif
