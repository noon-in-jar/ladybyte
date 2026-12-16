#include <ladybyte/platform/events.h>

namespace ladybyte::platform {
	namespace {
		void accumulate(Point& into, Point delta) {
			into.x += delta.x;
			into.y += delta.y;
		}
	}  // namespace

	bool coalesceEvents(const Event& old, Event& event) {
		if (old.metadata.window != event.metadata.window ||
		    old.metadata.device != event.metadata.device ||
		    old.metadata.surface != event.metadata.surface ||
		    old.metadata.synthetic != event.metadata.synthetic ||
		    old.payload.index() != event.payload.index()) {
			return false;
		}
		if (auto p = old.get<MouseMoved>()) {
			if (p->relative != event.get<MouseMoved>()->relative) {
				return false;
			}
			accumulate(std::get<MouseMoved>(event.payload).delta, p->delta);
		} else if (auto p = old.get<MouseScrolled>()) {
			auto& scroll = std::get<MouseScrolled>(event.payload);
			if (scroll.unit != p->unit) {
				return false;
			}
			accumulate(scroll.delta, p->delta);
		} else if (auto p = old.get<TouchMoved>()) {
			return p->contact == event.get<TouchMoved>()->contact;
		} else {
			return old.get<WindowResized>() || old.get<FramebufferResized>();
		}
		return true;
	}
}  // namespace ladybyte::platform
