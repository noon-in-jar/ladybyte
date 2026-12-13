#include <algorithm>
#include <ladybyte/core/events.h>
#include <ladybyte/core/logging.h>
namespace ladybyte::core {
	Nanoseconds eventTime() noexcept {
		return std::chrono::duration_cast<Nanoseconds>(
			std::chrono::steady_clock::now().time_since_epoch());
	}
	namespace {
		void accumulate(Point &into, Point delta) {
			into.x += delta.x;
			into.y += delta.y;
		}
		bool mergeTail(const Event &old, Event &event) {
			if (old.window != event.window || old.device != event.device ||
				old.synthetic != event.synthetic ||
				old.payload.index() != event.payload.index())
				return false;
			if (auto p = old.get<MouseMoved>()) {
				if (p->relative != event.get<MouseMoved>()->relative)
					return false;
				accumulate(std::get<MouseMoved>(event.payload).delta, p->delta);
			} else if (auto p = old.get<MouseScrolled>()) {
				auto &scroll = std::get<MouseScrolled>(event.payload);
				if (scroll.unit != p->unit)
					return false;
				accumulate(scroll.delta, p->delta);
			} else if (auto p = old.get<TouchMoved>())
				return p->contact == event.get<TouchMoved>()->contact;
			else
				return old.get<WindowResized>() ||
					   old.get<FramebufferResized>();
			return true;
		}
	} // namespace
	EventQueue::EventQueue(std::size_t capacity, bool merge,
						   memory::Allocator *allocator) :
		events(allocator ? allocator : &storage), limit(capacity),
		coalesce(merge) {
	}
	Publication EventQueue::publish(Event event) {
		std::unique_lock lock(mutex);
		++counters.received;
		if (stopped) {
			++counters.rejected;
			return Publication::closed;
		}
		const bool merged =
			coalesce && !events.empty() && mergeTail(events.back(), event);
		if (!merged && limit && events.size() >= limit) {
			++counters.rejected;
			lock.unlock();
			getLogger("Ladybyte").log(LogLevel::Warning, "Event queue full");
			return Publication::full;
		}
		event.sequence = next + 1;
		if (!event.timestamp.count())
			event.timestamp = eventTime();
		try {
			if (merged) {
				events.back() = std::move(event);
				++counters.merged;
			} else
				events.push_back(std::move(event));
		} catch (const std::bad_alloc &) {
			++counters.rejected;
			lock.unlock();
			getLogger("Ladybyte")
				.log(LogLevel::Error, "Event allocation failed");
			return Publication::noMemory;
		}
		++next;
		++counters.published;
		counters.peak = std::max<std::uint64_t>(counters.peak, events.size());
		auto notify	  = target;
		lock.unlock();
		ready.notify_one();
		if (notify)
			notify->wake();
		return merged ? Publication::merged : Publication::published;
	}
	std::optional<Event> EventQueue::pop() {
		std::lock_guard lock(mutex);
		if (events.empty())
			return {};
		Event event = std::move(events.front());
		events.pop_front();
		return event;
	}
	std::vector<Event> EventQueue::take(std::size_t count) {
		std::lock_guard	   lock(mutex);
		std::vector<Event> out;
		count = std::min(count, events.size());
		out.reserve(count);
		while (count--) {
			out.push_back(std::move(events.front()));
			events.pop_front();
		}
		return out;
	}
	void EventQueue::clear() {
		std::lock_guard lock(mutex);
		events.clear();
	}
	std::size_t EventQueue::size() const {
		std::lock_guard lock(mutex);
		return events.size();
	}
	QueueStats EventQueue::stats() const {
		std::lock_guard lock(mutex);
		return counters;
	}
	bool EventQueue::closed() const {
		std::lock_guard lock(mutex);
		return stopped;
	}
	void EventQueue::setWakeTarget(std::shared_ptr<WakeTarget> value) {
		std::lock_guard lock(mutex);
		target.swap(value);
	}
	void EventQueue::wake() {
		std::unique_lock lock(mutex);
		signaled	= true;
		auto notify = target;
		lock.unlock();
		ready.notify_all();
		if (notify)
			notify->wake();
	}
	bool EventQueue::wait(Nanoseconds timeout) {
		std::unique_lock lock(mutex);
		auto predicate = [&] { return stopped || signaled || !events.empty(); };
		if (timeout == Nanoseconds::max())
			ready.wait(lock, predicate);
		else if (!ready.wait_for(lock, timeout, predicate))
			return false;
		signaled = false;
		return !stopped || !events.empty();
	}
	void EventQueue::shutdown() {
		{
			std::lock_guard lock(mutex);
			stopped = true;
		}
		wake();
	}

	Subscription Dispatcher::add(Handler handler, Filter filter) {
		Subscription token;
		if (closed)
			return token;
		if (slots.use_count() > 1)
			slots = std::make_shared<Slots>(*slots);
		std::erase_if(*slots, [](auto &s) { return !s->active->load(); });
		token.active = std::make_shared<std::atomic_bool>(true);
		auto pos	 = std::upper_bound(
			slots->begin(), slots->end(), filter.stage,
			[](Stage stage, const auto &s) { return stage < s->filter.stage; });
		slots->insert(pos, std::make_shared<Slot>(
							   Slot{filter, std::move(handler), token.active}));
		return token;
	}
	std::optional<DispatchContext> Dispatcher::dispatch(const Event &e,
														bool allowClose) {
		if (closed || busy) {
			getLogger("Ladybyte")
				.log(LogLevel::Warning, "Closed or recursive dispatch");
			return {};
		}
		DispatchContext context;
		context.canCancel_ = allowClose && e.get<WindowCloseRequested>();
		busy			   = true;
		struct Guard {
			bool &flag;
			~Guard() {
				flag = false;
			}
		} guard{busy};
		auto snapshot = slots;
		for (auto &slot: *snapshot) {
			if (closed || context.stopped())
				break;
			auto &f = slot->filter;
			if (slot->active->load() && (!f.window || *f.window == e.window) &&
				(!f.device || *f.device == e.device) &&
				(!f.category || *f.category == e.category()))
				slot->handler(e, context);
		}
		return context;
	}
	void Dispatcher::shutdown() {
		closed = true;
		slots.reset();
	}
} // namespace ladybyte::core
