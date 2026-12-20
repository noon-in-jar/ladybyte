#pragma once

#include <ladybyte/core/export.h>

#include <memory>

namespace ladybyte::core {
  class EventDispatcher;

  /// Move-only subscription. Destruction disconnects without owning the dispatcher.
  class LB_CORE_API EventConnection final {
    public:
      EventConnection() = default;

      ~EventConnection();

      EventConnection(const EventConnection&) = delete;
      EventConnection& operator=(const EventConnection&) = delete;

      EventConnection(EventConnection&& other) noexcept;
      EventConnection& operator=(EventConnection&& other) noexcept;

      /// Stop future calls. Safe to repeat on the dispatcher thread.
      void disconnect() noexcept;
      /// True while the subscription and dispatcher remain active.
      [[nodiscard]] bool isConnected() const noexcept;

    private:
      friend class EventDispatcher;

      struct State;
      explicit EventConnection(const std::shared_ptr<State>& state) noexcept;

      std::weak_ptr<State> state_;
  };
}  // namespace ladybyte::core
