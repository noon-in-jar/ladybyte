#pragma once
#include <ladybyte/application/export.h>

#include <chrono>
#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace ladybyte::application {
  /// Application-owned scheduler. Submission and cancellation are thread-safe.
  class LB_APPLICATION_API EventLoop {
      friend class Application;

    public:
      using TaskId = std::uint64_t;
      using Callback = std::function<void()>;
      using Guard = std::optional<std::weak_ptr<void>>;
      using Duration = std::chrono::milliseconds;

      /// Zero indicates rejection. A supplied guard must still be live at dispatch.
      TaskId post(Callback callback, Guard owner = {});
      TaskId scheduleAfter(Duration delay, Callback callback, Guard owner = {});
      /// The first invocation follows one positive interval.
      TaskId scheduleEvery(Duration interval, Callback callback, Guard owner = {});
      /// Prevent future calls. Cannot interrupt an invocation already claimed.
      bool cancel(TaskId id);

    private:
      EventLoop();
      ~EventLoop();
      struct Impl;
      std::unique_ptr<Impl> impl_;
      TaskId submit(Duration delay, Duration repeat, Callback callback, Guard owner);
      std::string initialize();
      std::string dispatch(const bool& quit);
      void wait(Duration limit);
      void shutdown();
  };
}  // namespace ladybyte::application
