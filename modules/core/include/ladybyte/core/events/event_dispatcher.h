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
  /// Single-threaded, ordered delivery. Keep alive until publication completes.
  class LB_CORE_API EventDispatcher {
    public:
      /// Whether any dispatcher is delivering callbacks on this thread.
      static bool dispatching();
      EventDispatcher() = default;
      virtual ~EventDispatcher();

      EventDispatcher(const EventDispatcher&) = delete;
      EventDispatcher& operator=(const EventDispatcher&) = delete;
      EventDispatcher(EventDispatcher&&) = delete;
      EventDispatcher& operator=(EventDispatcher&&) = delete;

      /// @tparam T Event filter, including derived types.
      /// @param listener Borrowed until disconnection.
      /// @return Keep this connection alive to continue delivery.
      template <std::derived_from<Event> T = Event>
      [[nodiscard]] EventConnection subscribe(EventListener& listener) {
        return subscribe<T>([&listener](const T& event) {
          listener.onEvent(event);
        });
      }

      /// @tparam T Event filter, including derived types.
      /// @param listener Owned callback. Captured references must remain valid.
      /// @return Keep this connection alive to continue delivery.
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

      /// Borrow event until all matching calls complete. Listener exceptions propagate.
      template <std::derived_from<Event> T = Event>
      void publish(const T& event) {
        publishEvent(event);
      }

    private:
      EventConnection addListener(std::function<void(const Event&)> callback);
      /// Borrow event until all matching calls complete. Listener exceptions propagate.
      void publishEvent(const Event& event);
      void removeDisconnected();

      std::vector<std::shared_ptr<EventConnection::State>> listeners_;
  };
}  // namespace ladybyte::core
