#pragma once
#include <ladybyte/core/time/clock.h>
#include <ladybyte/platform/context.h>

#include <map>

#include <detail/capabilities.h>

namespace ladybyte::platform::detail {
	enum class LinuxDisplaySource {
		None,
		Wayland,
		X11
	};

	constexpr LinuxDisplaySource preferredDisplaySource(bool waylandAvailable,
	                                                    bool x11Available) noexcept {
		return waylandAvailable ? LinuxDisplaySource::Wayland
		       : x11Available   ? LinuxDisplaySource::X11
		                        : LinuxDisplaySource::None;
	}

	// One native event stream, shared by every surface on this connection.
	struct LinuxConnection {
		struct Fixture;
		virtual ~LinuxConnection() = default;
		virtual void describe_capabilities(CapabilityRegistry& registry) const noexcept = 0;
		virtual WindowBackend displayBackend() const noexcept = 0;

		void observe(Context& context) {
			owner = &context;
			observed();
		}

		virtual int descriptor() const = 0;
		// Shorten the wait for buffered events or a backend deadline. Zero
		// readiness means preparation failed and there is no read to finish.
		virtual short prepare(core::time::Nanoseconds& timeout) = 0;
		// Pair with successful preparation even on timeout or interruption.
		virtual bool finish(short readiness) = 0;
		virtual bool dispatch() = 0;
		virtual bool connectionHealthy() const noexcept = 0;
		virtual bool displayEnumerationAvailable() const noexcept = 0;
		virtual bool displaySnapshotAvailable() const noexcept = 0;
		virtual bool displayHotplugAvailable() const noexcept = 0;
		virtual bool refreshDisplaySnapshot() noexcept = 0;

		virtual void displayIdentitiesChanged(const std::map<core::u64, DisplayId>&) noexcept {}

		bool poll();

		virtual bool primaryDisplayAvailable() const noexcept {
			return false;
		}

		virtual core::u64 primaryDisplayKey() const noexcept {
			return 0;
		}

		const std::map<core::u64, DisplayId>& displayIdentities() const noexcept;
		static bool refreshSources(Context&) noexcept;

	protected:
		virtual void observed() {}

		void registerDisplay(DisplayId id, WindowBackend backend) {
			if (owner) {
				owner->registerDisplay(id, backend);
			}
		}

		bool syncDisplays(WindowBackend backend,
		                  std::span<const core::u64> keys,
		                  bool announceConnections = true) {
			bool succeeded{};
			if (owner) {
				owner->syncDisplays(backend, keys, 0, announceConnections, &succeeded);
			}
			return succeeded;
		}

		void publish(Payload payload, DeviceId device = {});

		void capabilities_changed() const noexcept {
			if (owner) {
				owner->refresh_capabilities();
			}
		}

	private:
		Context* owner{};
	};

	void describe_x11(CapabilityRegistry&, bool text, bool touch, bool monitorHotplug) noexcept;
	void describe_wayland(CapabilityRegistry&, bool scaled, bool seat, bool composition) noexcept;
}  // namespace ladybyte::platform::detail
