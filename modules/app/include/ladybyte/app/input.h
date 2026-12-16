/// @file
/// @brief Per-window and per-device input snapshots.
#pragma once
#include <ladybyte/app/events.h>
#include <ladybyte/core/types.h>

#include <map>
#include <set>

namespace ladybyte::app {
	/// @brief Track held controls and both transition sets within a frame.
	/// @tparam T Copyable, ordered key or button identity for std::set.
	template <class T>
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
		/// @param key Control whose state is changing.
		void press(T key) {
			if (down.insert(key).second) {
				pressed.insert(key);
			}
		}

		/// @brief Release a held control, preserving any press earlier in this
		/// frame.
		/// @param key Control whose state is changing.
		void release(T key) {
			if (down.erase(key)) {
				released.insert(key);
			}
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
		Buttons<Button> mouse;
		/// @brief Modifier mask from the latest keyboard event.
		unsigned modifiers{};
		/// @brief Last absolute pointer position.
		Point position{};
		/// @brief Accumulated movement this frame.
		Point movement{};
		/// @brief Scroll distance in lines this frame.
		Point lines{};
		/// @brief Scroll distance in pixels this frame.
		Point pixels{};
		/// @brief Active touch positions indexed by contact ID.
		std::map<platform::TouchId, Point> contacts;
		/// @brief Last reported value for each gamepad axis.
		std::map<Axis, core::f32> axes;
		/// @brief Whether the gamepad is connected.
		bool connected{};
	};

	/// @brief Maintain independent state for each window and device pair.
	class Input {
		using Target = std::pair<WindowId, DeviceId>;
		std::map<Target, InputState> states;
		friend class Application;
		/// @brief Reset per-frame movement, scroll and transition accumulators.
		void begin();
		/// @brief Update state and return synthetic releases for lost input.
		std::vector<Event> apply(const Event&);

	public:
		/// @brief Look up input without creating a device.
		/// @param window Window identity associated with the events.
		/// @param device Source identity, defaulting to zero.
		/// @return Borrowed state or an empty snapshot for unknown targets.
		/// Re-query after window destruction or shutdown.
		const InputState& state(WindowId window, DeviceId device = {}) const;
	};
}  // namespace ladybyte::app
