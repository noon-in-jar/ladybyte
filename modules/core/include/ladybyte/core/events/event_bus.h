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
  class LB_CORE_API EventBus final : public EventDispatcher {
    public:
      // Transfer ownership when the concrete event type is known only at runtime.
      void post(std::unique_ptr<Event> event);

      template <std::derived_from<Event> T>
      void post(const T& event) {
        enqueue(event);
      }

      template <std::derived_from<Event> T>
      void post(T&& event) {
        enqueue(std::move(event));
      }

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
