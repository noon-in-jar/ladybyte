/// @file
/// @brief Per-window and per-device input snapshots.
#pragma once
#include <ladybyte/core/events.h>
#include <map>
#include <set>
namespace ladybyte::app {
	/// @brief Track held controls and both transition sets within a frame.
	/// @tparam T Ordered key or button identity.
	template<class T>
	struct Buttons {
		/// @brief Controls currently held.
		std::set<T> down;
		/// @brief Controls held at frame start.
		std::set<T> previous;
		/// @brief Controls pressed during this frame.
		std::set<T> pressed;
		/// @brief Controls released during this frame.
		std::set<T> released;
		/// @brief Save the held set and clear this frame's transition sets.
		void begin() {
			previous = down;
			pressed.clear();
			released.clear();
		}
		/// @brief Record a transition only when the control was up.
		void press(T key) {
			if (down.insert(key).second)
				pressed.insert(key);
		}
		/// @brief Release a held control, preserving any press earlier in this
		/// frame.
		void release(T key) {
			if (down.erase(key))
				released.insert(key);
		}
	};
	/// @brief Buttons, modifiers, pointer deltas, scroll totals and active
	/// contacts.
	struct InputState {
		/// @brief Physical key transitions.
		Buttons<unsigned> keys;
		/// @brief Gamepad button transitions.
		Buttons<unsigned> gamepad;
		/// @brief Mouse button transitions.
		Buttons<core::Button> mouse;
		/// @brief Modifier mask from the latest keyboard event.
		unsigned modifiers{};
		/// @brief Last absolute pointer position.
		core::Point position{};
		/// @brief Accumulated movement this frame.
		core::Point movement{};
		/// @brief Scroll distance in lines this frame.
		core::Point lines{};
		/// @brief Scroll distance in pixels this frame.
		core::Point pixels{};
		/// @brief Active touch positions indexed by contact ID.
		std::map<std::int64_t, core::Point> contacts;
		/// @brief Last reported value for each gamepad axis.
		std::map<core::Axis, float> axes;
		/// @brief Whether the gamepad is connected.
		bool connected{};
	};
	/// @brief Maintain independent state for each window and device pair.
	class Input {
		using Target = std::pair<core::WindowId, core::DeviceId>;
		std::map<Target, InputState> states;
		friend class Application;
		/// @brief Reset per-frame movement, scroll and transition accumulators.
		void begin();
		/// @brief Update state and return synthetic releases for lost input.
		std::vector<core::Event> apply(const core::Event &);

	  public:
		/// @brief Look up input without creating a device.
		/// @param window Window identity associated with the events.
		/// @param device Source identity, defaulting to zero.
		/// @return Borrowed state or an empty snapshot for unknown targets.
		/// Re-query after window destruction or shutdown.
		const InputState &state(core::WindowId window,
								core::DeviceId device = 0) const;
	};
} // namespace ladybyte::app
