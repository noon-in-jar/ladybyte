#pragma once

#include <ladybyte/core/events/event_connection.h>
#include <ladybyte/core/events/event_listener.h>

#include <concepts>
#include <functional>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

namespace ladybyte::core {
  // Synchronous delivery on the caller's thread, in subscription order.
  class LB_CORE_API EventDispatcher {
    public:
      EventDispatcher() = default;
      virtual ~EventDispatcher();

      EventDispatcher(const EventDispatcher&) = delete;
      EventDispatcher& operator=(const EventDispatcher&) = delete;
      EventDispatcher(EventDispatcher&&) = delete;
      EventDispatcher& operator=(EventDispatcher&&) = delete;

      // The listener must outlive its subscription.
      template <std::derived_from<Event> T = Event>
      [[nodiscard]] EventConnection subscribe(EventListener& listener) {
        return subscribe<T>([&listener](const T& event) {
          listener.onEvent(event);
        });
      }

      template <std::derived_from<Event> T = Event>
      [[nodiscard]] EventConnection subscribe(
        std::type_identity_t<std::function<void(const T&)>> listener) {
        if (!listener) {
          return {};
        }

        return addListener([listener = std::move(listener)](const Event& event) {
          if (const auto* match = dynamic_cast<const T*>(&event)) {
            listener(*match);
          }
        });
      }

      template <std::derived_from<Event> T = Event>
      void publish(const T& event) {
        publishEvent(event);
      }

    private:
      EventConnection addListener(std::function<void(const Event&)> callback);
      void publishEvent(const Event& event);
      void removeDisconnected();

      std::vector<std::shared_ptr<EventConnection::State>> listeners_;
  };
}  // namespace ladybyte::core
