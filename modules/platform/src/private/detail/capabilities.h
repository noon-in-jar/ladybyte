#pragma once
#include <ladybyte/platform/capabilities.h>

#include <initializer_list>

namespace ladybyte::platform::detail {
	struct CapabilityRegistry {
		PlatformCapabilitySnapshot snapshot;

		void set(PlatformCapability capability, CapabilityInfo info) noexcept {
			const auto index = static_cast<std::size_t>(capability);
			if (index < snapshot.entries.size() &&
			    info.support >= snapshot.entries[index].support) {
				snapshot.entries[index] = info;
			}
		}

		void add(std::initializer_list<PlatformCapability> capabilities,
		         CapabilitySupport support = CapabilitySupport::Supported,
		         CapabilityRequirement requirements = {}) noexcept {
			for (auto capability : capabilities) {
				set(capability, {support, requirements});
			}
		}

		void replace(PlatformCapability capability, CapabilityInfo info) noexcept {
			const auto index = static_cast<std::size_t>(capability);
			if (index < snapshot.entries.size()) {
				snapshot.entries[index] = info;
			}
		}
	};
}  // namespace ladybyte::platform::detail
