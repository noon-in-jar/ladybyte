#include <ladybyte/core/events/event_bus.h>

#include <cstddef>
#include <utility>

namespace ladybyte::core {
  void EventBus::post(std::unique_ptr<Event> event) {
    if (event) {
      pending_.push_back(std::move(event));
    }
  }

  void EventBus::dispatch() {
    if (dispatching_) {
      return;
    }

    dispatching_ = true;
    try {
      // Events posted by listeners belong to the next batch.
      const auto count = pending_.size();
      for (std::size_t i = 0; i < count; ++i) {
        auto event = std::move(pending_.front());
        pending_.pop_front();
        publish(*event);
      }
    } catch (...) {
      dispatching_ = false;
      throw;
    }
    dispatching_ = false;
  }
}  // namespace ladybyte::core
