#pragma once
#include <vector>

#include <detail/linux/connection.h>

namespace ladybyte::platform::detail {
	// Registry callbacks may fail before we can even remember a global.
	// Only a new registry can recover an observation lost in that case.
	template <class Pending = std::map<uint32_t, uint32_t>>
	struct WaylandOutputs {
		Pending unresolved;
		bool incomplete{};
		bool valid{};

		// Native callbacks only record failure. The caller retains all proxies
		// until the operation returns and marks the connection lost once.
		bool dispatch(auto operation, auto disconnect) noexcept {
			if (!incomplete) {
				const int result = operation();
				if (result >= 0 && !incomplete) {
					return true;
				}
			}
			disconnect();
			return false;
		}

		template <class Bind>
		void bind(uint32_t name, uint32_t version, Bind create) noexcept {
			try {
				if (create()) {
					unresolved.erase(name);
					return;
				}
			} catch (...) {
			}
			try {
				unresolved.insert_or_assign(name, version);
			} catch (...) {
				incomplete = true;
			}
		}

		template <class Outputs, class Retry, class Commit>
		bool synchronize(const Outputs& outputs, Retry retry, Commit commit) noexcept {
			if (incomplete) {
				return false;
			}
			try {
				for (auto it = unresolved.begin(); it != unresolved.end();) {
					const auto [name, version] = *it++;
					retry(name, version);
				}
				if (incomplete || !unresolved.empty()) {
					return false;
				}
				std::vector<core::u64> keys;
				keys.reserve(outputs.size());
				for (const auto& entry : outputs) {
					keys.push_back(entry.first);
				}
				if (!commit(keys)) {
					return false;
				}
				valid = true;
				return true;
			} catch (...) {
				return false;
			}
		}

		static void assign(auto& outputs, const std::map<core::u64, DisplayId>& ids) noexcept {
			for (auto& [name, output] : outputs) {
				const auto found = ids.find(name);
				output->id = found == ids.end() ? DisplayId{} : found->second;
			}
		}
	};
}  // namespace ladybyte::platform::detail
