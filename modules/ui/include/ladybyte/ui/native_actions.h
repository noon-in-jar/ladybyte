#pragma once
#include <ladybyte/core/events/event_dispatcher.h>

#include <functional>
#include <utility>

namespace ladybyte::ui {
  /// Native navigation or lifecycle intent, distinct from an ordinary key press.
  enum class NativeAction { Back, Close, Quit };

  /// Published synchronously before an unhandled native action takes its default.
  struct NativeActionRequested final : core::Event {
    explicit NativeActionRequested(NativeAction value) : action(value) {}
    const NativeAction action;
    void cancel() const noexcept { cancelled_ = true; }
    bool cancelled() const noexcept { return cancelled_; }
  private:
    mutable bool cancelled_{};
  };

  /// One contract for each UI context. Hosts own the platform exit operation.
  /// Keep event connections alive. All calls belong on the UI thread.
  class NativeActions {
  public:
    core::EventDispatcher events;

    /// Host entry point. Returns true if the default action may proceed.
    /// A recursive request is consumed instead of recursively delivering it.
    bool dispatch(NativeAction action) {
      if (dispatching_) return false;
      struct Guard {
        bool& active;
        ~Guard() { active = false; }
      } guard{dispatching_};
      dispatching_ = true;
      NativeActionRequested request(action);
      events.publish(request);
      return !request.cancelled();
    }

    /// True on hosts that can intentionally finish the application.
    bool canExit() const noexcept { return bool(exit_); }

    /// Explicit confirmed exit. Does not publish the same request again.
    /// Returns false on Web/iOS or an unattached context; these hosts must
    /// not be programmatically terminated. The host queues its own teardown.
    bool exit() {
      if (!exit_) return false;
      auto callback = exit_;
      callback();
      return true;
    }

    /// Host-only: install the graceful exit operation before mounting UI.
    void setExitHandler(std::function<void()> handler) { exit_ = std::move(handler); }

  private:
    bool dispatching_{};
    std::function<void()> exit_;
  };
}
