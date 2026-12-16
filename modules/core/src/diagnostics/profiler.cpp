#include <ladybyte/core/diagnostics/profiler.h>

#include <atomic>
#include <mutex>

namespace ladybyte::core::diagnostics {
	namespace {
#if LADYBYTE_ENABLE_PROFILING
		struct Registration {
			ProfileSink sink{};
			void* context{};
		};

		constinit std::mutex registrationMutex;
		constinit Registration registration;
		constinit std::atomic_bool enabled{false};
#endif
	}  // namespace

	void setProfileSink(ProfileSink sink, void* context) noexcept {
#if LADYBYTE_ENABLE_PROFILING
		std::lock_guard lock(registrationMutex);
		registration = {sink, context};
		enabled.store(sink != nullptr);
#else
		(void)sink;
		(void)context;
#endif
	}

	bool profilingEnabled() noexcept {
#if LADYBYTE_ENABLE_PROFILING
		return enabled.load();
#else
		return false;
#endif
	}

	ProfileScope::ProfileScope(std::string_view name) noexcept
	    : name(name),
	      active(profilingEnabled()) {
		if (active) {
			start = time::now();
		}
	}

	ProfileScope::~ProfileScope() noexcept {
#if LADYBYTE_ENABLE_PROFILING
		thread_local bool reporting = false;
		if (!active || reporting) {
			return;
		}

		const auto duration = std::chrono::duration_cast<time::Nanoseconds>(time::now() - start);
		Registration current;
		{
			std::lock_guard lock(registrationMutex);
			current = registration;
		}
		if (current.sink) {
			reporting = true;
			current.sink({name, start, duration, std::this_thread::get_id()}, current.context);
			reporting = false;
		}
#endif
	}
}  // namespace ladybyte::core::diagnostics
