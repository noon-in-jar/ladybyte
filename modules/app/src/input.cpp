#include <ladybyte/app/input.h>

#include <algorithm>
#include <cmath>

namespace ladybyte::app {
	const InputState& Input::state(WindowId w, DeviceId d) const {
		static const InputState empty;
		auto it = states.find({w, d});
		return it == states.end() ? empty : it->second;
	}

	void Input::begin() {
		for (auto& [target, s] : states) {
			s.keys.begin();
			s.mouse.begin();
			s.gamepad.begin();
			s.movement = s.lines = s.pixels = {};
		}
	}

	std::vector<Event> Input::apply(const Event& e) {
		std::vector<Event> recovery;
		bool all = e.get<ApplicationSuspended>() || e.get<ApplicationDeactivated>() ||
		           e.get<ApplicationEnteredBackground>();
		bool capture = e.get<MouseCaptureLost>();
		bool disconnected = e.metadata.device &&
		                    (e.is<GamepadDisconnected>() || e.is<platform::DeviceDisconnected>());
		if (all || capture || disconnected || e.get<WindowUnfocused>() ||
		    e.get<WindowDestroyed>() || e.get<SurfaceDestroyed>()) {
			for (auto& [target, s] : states) {
				auto [w, d] = target;
				if (disconnected ? d != e.metadata.device : (!all && w != e.metadata.window)) {
					continue;
				}
				if (capture && e.metadata.device && d != e.metadata.device) {
					continue;
				}
				auto release = [&](Payload p) {
					recovery.push_back(
					    {std::move(p), {w, d, true, e.metadata.timestamp, e.metadata.sequence}});
				};
				while (!s.mouse.down.empty()) {
					auto b = *s.mouse.down.begin();
					release(MouseButtonReleased{b, s.position});
					s.mouse.release(b);
				}
				if (capture) {
					continue;
				}
				while (!s.keys.down.empty()) {
					auto k = *s.keys.down.begin();
					release(KeyReleased{k});
					s.keys.release(k);
				}
				while (!s.gamepad.down.empty()) {
					auto b = *s.gamepad.down.begin();
					release(GamepadButtonReleased{b});
					s.gamepad.release(b);
				}
				for (auto& [id, p] : s.contacts) {
					release(TouchCancelled{id, p});
				}
				s.contacts.clear();
				s.axes.clear();
				s.modifiers = 0;
				if (disconnected) {
					s.connected = false;
				}
			}
			if (e.get<WindowDestroyed>()) {
				std::erase_if(states, [&](auto& entry) {
					return entry.first.first == e.metadata.window;
				});
			}
			return recovery;
		}
		if (e.is<platform::DeviceConnected>() && e.metadata.device) {
			states[{e.metadata.window, e.metadata.device}].connected = true;
			return recovery;
		}
		const auto group = category(e);
		if (group != Category::Keyboard && group != Category::Mouse && group != Category::Touch &&
		    group != Category::Gamepad) {
			return {};
		}
		auto& s = states[{e.metadata.window, e.metadata.device}];
		s.connected = true;
		if (auto p = e.get<KeyPressed>()) {
			s.keys.press(p->physical);
			s.modifiers = p->modifiers;
		}
		if (auto p = e.get<KeyRepeated>()) {
			s.modifiers = p->modifiers;
		}
		if (auto p = e.get<KeyReleased>()) {
			s.keys.release(p->physical);
			s.modifiers = p->modifiers;
		}
		if (auto p = e.get<MouseButtonPressed>()) {
			s.mouse.press(p->button);
			s.position = p->position;
		}
		if (auto p = e.get<MouseButtonReleased>()) {
			s.mouse.release(p->button);
			s.position = p->position;
		}
		if (auto p = e.get<MouseMoved>()) {
			if (!p->relative) {
				s.position = p->position;
			}
			s.movement.x += p->delta.x;
			s.movement.y += p->delta.y;
		}
		if (auto p = e.get<MouseScrolled>()) {
			auto& v = p->unit == ScrollUnit::Lines ? s.lines : s.pixels;
			v.x += p->delta.x;
			v.y += p->delta.y;
		}
		if (auto p = e.get<TouchStarted>()) {
			s.contacts[p->contact] = p->position;
		}
		if (auto p = e.get<TouchMoved>(); p && s.contacts.contains(p->contact)) {
			s.contacts[p->contact] = p->position;
		}
		if (auto p = e.get<TouchEnded>()) {
			s.contacts.erase(p->contact);
		}
		if (auto p = e.get<TouchCancelled>()) {
			s.contacts.erase(p->contact);
		}
		if (auto p = e.get<GamepadButtonPressed>()) {
			s.gamepad.press(p->button);
		}
		if (auto p = e.get<GamepadButtonReleased>()) {
			s.gamepad.release(p->button);
		}
		if (auto p = e.get<GamepadAxisChanged>()) {
			s.axes[p->axis] =
			    std::isfinite(p->value)
			        ? std::clamp(p->value, p->axis >= Axis::LeftTrigger ? 0.f : -1.f, 1.f)
			        : 0.f;
		}
		return {};
	}
}  // namespace ladybyte::app
