#pragma once

#include <ladybyte/core/events/event_dispatcher.h>

#include <concepts>
#include <deque>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <typeinfo>
#include <utility>

namespace ladybyte::core {
  /// Dispatcher with a single-threaded FIFO queue of owned events.
  class LB_CORE_API EventBus final : public EventDispatcher {
    public:
      /// Take ownership of a polymorphic event. Ignore null.
      void post(std::unique_ptr<Event> event);

      /// Copy a concrete event. Throws std::invalid_argument on slicing.
      template <std::derived_from<Event> T>
      void post(const T& event) {
        enqueue(event);
      }

      /// Move a concrete event. Throws std::invalid_argument on slicing.
      template <std::derived_from<Event> T>
      void post(T&& event) {
        enqueue(std::move(event));
      }

      /// Drain the initial batch. Nested dispatch is ignored. Exceptions leave later events queued.
      void dispatch();

    private:
      template <typename T>
      void enqueue(T&& event) {
        using Value = std::remove_cvref_t<T>;
        if (typeid(event) != typeid(Value)) {
          throw std::invalid_argument("Posting through a base reference would slice the event.");
        }
        post(std::make_unique<Value>(std::forward<T>(event)));
      }

      std::deque<std::unique_ptr<Event>> pending_;
      bool dispatching_ = false;
  };
}  // namespace ladybyte::core
