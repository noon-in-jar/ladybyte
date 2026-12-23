#if defined(_WIN32) && !defined(NOMINMAX)
  #define NOMINMAX
#endif

#include <ladybyte/event_loop.h>

#include <SDL3/SDL_events.h>

#include <algorithm>
#include <condition_variable>
#include <map>
#include <mutex>
#include <utility>
#include <uv.h>

namespace ladybyte::application {
  using Clock = std::chrono::steady_clock;

  static Clock::time_point deadline(EventLoop::Duration delay) {
    auto now = Clock::now();
    if (delay <= delay.zero()) {
      return now;
    }
    auto remaining =
      std::chrono::duration_cast<EventLoop::Duration>(Clock::time_point::max() - now);
    return delay > remaining ? Clock::time_point::max() : now + delay;
  }

  struct EventLoop::Impl {
      struct Task {
          TaskId id;
          Duration repeat;
          Callback callback;
          Guard owner;
      };

      using Queue = std::multimap<Clock::time_point, Task>;
      Queue queue;
      TaskId next{1}, repeating{};
      std::mutex mutex;
      std::condition_variable posted;
      bool accepting{true}, initialized{}, waiting{}, posting{}, pending{};
      Uint32 wakeEvent{};

      uv_loop_t loop{};
      uv_async_t async{};
      uv_timer_t timer{};
      bool dirty{true};

      // SDL can invoke event filters synchronously. Never hold the queue lock there.
      void notify(std::unique_lock<std::mutex>& lock) {
        if (!initialized) {
          return;
        }
        pending = true;
        if (uv_async_send(&async) != 0) {
          dirty = true;  // SDL can still wake the UI to service the queue.
        }
        if (waiting && !posting) {
          posting = true;
          SDL_Event event{};
          event.type = wakeEvent;
          lock.unlock();
          SDL_PushEvent(&event);
          lock.lock();
          posting = false;
          posted.notify_one();
        }
      }

      void close() {
        uv_walk(
          &loop,
          [](uv_handle_t* handle, void*) {
            uv_close(handle, nullptr);
          },
          nullptr);
        uv_run(&loop, UV_RUN_DEFAULT);
        if (uv_loop_close(&loop) != 0) {
          std::terminate();  // Storage cannot be released with live handles.
        }
      }
  };

  EventLoop::EventLoop()
    : impl_(std::make_unique<Impl>()) {
  }

  EventLoop::~EventLoop() = default;

  std::string EventLoop::initialize() {
    auto& s = *impl_;
    std::lock_guard lock(s.mutex);
    s.wakeEvent = SDL_RegisterEvents(1);
    if (!s.wakeEvent) {
      return "Could not register SDL wake event";
    }
    if (int error = uv_loop_init(&s.loop)) {
      return uv_strerror(error);
    }
    int error = uv_async_init(&s.loop, &s.async, [](uv_async_t* handle) {
      static_cast<Impl*>(handle->data)->dirty = true;
    });
    if (!error) {
      error = uv_timer_init(&s.loop, &s.timer);
    }
    if (error) {
      s.close();
      return uv_strerror(error);
    }
    s.async.data = s.timer.data = &s;
    s.dirty = s.initialized = s.accepting = true;
    return {};
  }

  void EventLoop::shutdown() {
    auto& s = *impl_;
    Impl::Queue discarded;
    std::unique_lock lock(s.mutex);
    s.accepting = false;
    s.posted.wait(lock, [&] {
      return !s.posting;
    });
    discarded.swap(s.queue);
    if (s.initialized) {
      s.initialized = false;
      s.close();
    }
  }

  EventLoop::TaskId EventLoop::post(Callback callback, Guard owner) {
    return scheduleAfter({}, std::move(callback), owner);
  }

  EventLoop::TaskId EventLoop::scheduleAfter(Duration delay, Callback callback, Guard owner) {
    return submit(delay, {}, std::move(callback), owner);
  }

  EventLoop::TaskId EventLoop::scheduleEvery(Duration interval, Callback callback, Guard owner) {
    if (interval <= Duration::zero()) {
      return 0;
    }
    return submit(interval, interval, std::move(callback), owner);
  }

  EventLoop::TaskId
  EventLoop::submit(Duration delay, Duration repeat, Callback callback, Guard owner) {
    auto& s = *impl_;
    std::unique_lock lock(s.mutex);
    if (!s.accepting || !callback || !s.next || (owner && owner->expired())) {
      return 0;
    }
    auto id = s.next++;
    s.queue.emplace(deadline(delay), Impl::Task{id, repeat, std::move(callback), owner});
    s.notify(lock);
    return id;
  }

  bool EventLoop::cancel(TaskId id) {
    auto& s = *impl_;
    Impl::Queue::node_type discarded;
    std::unique_lock lock(s.mutex);
    if (id && id == s.repeating) {
      s.repeating = 0;
      return true;
    }
    auto it = std::ranges::find_if(s.queue, [id](auto& entry) {
      return entry.second.id == id;
    });
    if (it == s.queue.end()) {
      return false;
    }
    discarded = s.queue.extract(it);
    s.notify(lock);
    return true;
  }

  std::string EventLoop::dispatch(const bool& quit) {
    auto& s = *impl_;
    std::unique_lock lock(s.mutex);
    s.pending = false;
    uv_run(&s.loop, UV_RUN_NOWAIT);
    if (!s.dirty) {
      return {};
    }
    // Leave dirty set across exceptions and quit so the next run resumes pending work.
    const auto now = Clock::now();
    const auto cutoff = s.next - 1;
    while (!quit && !s.queue.empty() && s.queue.begin()->first <= now) {
      if (s.queue.begin()->second.id > cutoff) {
        break;
      }
      auto node = s.queue.extract(s.queue.begin());
      auto& task = node.mapped();
      if (task.repeat.count()) {
        s.repeating = task.id;
      }
      lock.unlock();
      auto alive = [&] {
        return !task.owner || !task.owner->expired();
      };
      try {
        if (alive()) {
          task.callback();
        }
      } catch (...) {
        std::lock_guard guard(s.mutex);
        s.repeating = 0;
        throw;
      }
      lock.lock();
      if (std::exchange(s.repeating, 0) && alive()) {
        node.key() = deadline(task.repeat);
        s.queue.insert(std::move(node));
      } else {
        lock.unlock();
        node = {};
        lock.lock();
      }
    }
    if (quit) {
      return {};
    }
    uv_timer_stop(&s.timer);
    if (!s.queue.empty()) {
      uv_update_time(&s.loop);
      auto delay = std::chrono::ceil<Duration>(s.queue.begin()->first - Clock::now());
      int error = uv_timer_start(
        &s.timer,
        [](uv_timer_t* handle) {
          static_cast<Impl*>(handle->data)->dirty = true;
        },
        std::max(delay, Duration::zero()).count(),
        0);
      if (error) {
        return uv_strerror(error);
      }
    }
    s.dirty = false;
    return {};
  }

  void EventLoop::wait(Duration limit) {
    auto& s = *impl_;
    std::unique_lock lock(s.mutex);
    uv_update_time(&s.loop);
    int timeout = uv_backend_timeout(&s.loop);
    // Bound recovery time if an SDL filter rejects a wake event.
    limit = std::min(limit, Duration(100));
    if (timeout >= 0) {
      limit = std::min(limit, Duration(timeout));
    }
    if (s.pending || limit.count() <= 0) {
      return;
    }
    s.waiting = true;
    lock.unlock();
    SDL_WaitEventTimeout(nullptr, static_cast<int>(limit.count()));
    lock.lock();
    s.waiting = false;
  }
}  // namespace ladybyte::application
