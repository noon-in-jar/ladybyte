#pragma once
#include <ladybyte/application/export.h>
#include <ladybyte/core/events/event_dispatcher.h>
#include <ladybyte/core/math/types.h>
#include <ladybyte/event_loop.h>
#include <ladybyte/graphics.h>
#include <ladybyte/platform.h>
#include <ladybyte/ui.h>

#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <utility>
#include <vector>

/// Main-thread desktop hosting and scheduling.
namespace ladybyte::application {
  namespace detail { class WindowOutputSampler; }
  /// Optional adapter for already opened gamepads. One adapter targets one UI context.
  class LB_APPLICATION_API GamepadNavigation {
    public:
      using Clock = std::chrono::steady_clock;
      GamepadNavigation();
      /// Map platform button numbers to UI logical keys.
      std::map<std::uint8_t, std::uint32_t> buttons;
      int deadZone{16000};
      std::chrono::milliseconds delay{350}, interval{110};
      /// Feed delivered platform events and tick held directions on the UI thread.
      bool input(ui::Context&, const platform::PlatformEvent&, Clock::time_point);
      bool tick(ui::Context&, Clock::time_point);

      Clock::time_point deadline() const {
        return next_;
      }

      void reset();

    private:
      std::uint32_t device_{}, held_{};
      int x_{}, y_{};
      Clock::time_point next_{Clock::time_point::max()};
  };

  /// Owns a UI context for one externally owned window.
  class LB_APPLICATION_API WindowUiHost {
      friend class Application;

    public:
      /// Borrow the live window for input and software presentation.
      explicit WindowUiHost(platform::Window&);
      /// End any text input session started by this host.
      ~WindowUiHost();

      /// Return the platform lookup key.
      platform::WindowId id() const {
        return id_;
      }

      /// Construct the window's single UI root and borrow it from the context.
      /// @throws std::logic_error if a root exists or input dispatch is active.
      template <std::derived_from<ui::Element> T, typename... Args>
      T& createElement(Args&&... args) {
        return ui_.createElement<T>(std::forward<Args>(args)...);
      }

      /// Ask the owning application to close this window after callbacks return.
      void requestClose() {
        closeRequested_ = true;
      }

      /// Queue one native Back request for the next event-loop pass.
      void requestBack() noexcept { backRequested_ = true; }

      std::weak_ptr<void> lifetime() const {
        return lifetime_;
      }

      /// Borrow the tree until host destruction.
      ui::Context& ui() {
        return ui_;
      }

      /// @return True after presentation, false for a clean frame, or an error string.
      [[nodiscard]] core::Result<bool, std::string> renderIfNeeded();

    private:
      void onEvent(const platform::PlatformEvent&);
      void syncSize();
      std::shared_ptr<void> lifetime_{std::make_shared<int>()};
      platform::WindowId id_;
      graphics::Surface surface_;
      ui::Context ui_;
      bool closeRequested_{}, nativeCloseRequested_{}, backRequested_{}, typing_{};
      float scale_ = 1;
      math::Vec2 toLogical_{1, 1};
      std::unique_ptr<detail::WindowOutputSampler> windowOutput_;
      core::EventConnection connection_;
  };

  struct Initialized final : core::Event {};

  struct Startup final : core::Event {};

  struct QuitRequested final : core::Event {};

  /// Synchronous veto before removing a window or its parent.
  struct WindowClosing final : core::Event {
      explicit WindowClosing(platform::WindowId id)
        : windowId(id) {
      }

      platform::WindowId windowId;

      void cancel() const noexcept {
        cancelled_ = true;
      }

      bool cancelled() const noexcept {
        return cancelled_;
      }

    private:
      mutable bool cancelled_{};
  };

  struct Shutdown final : core::Event {};

  /// Owns the platform manager, timers and window hosts.
  class LB_APPLICATION_API Application {
      using Clock = std::chrono::steady_clock;

    public:
      ~Application();

      /// Synchronous main-thread notifications. Keep the subscription handle alive.
      core::EventDispatcher lifecycle;

      /// Acquire video once. Window creation also calls this when needed.
      [[nodiscard]] core::Result<void, std::string> initialize();

      bool isInitialized() const noexcept {
        return manager_.isInitialized();
      }

      /// Stop the current or next run on the main thread, preserving live hosts.
      void requestQuit();

      bool quitRequested() const noexcept {
        return quitRequested_;
      }

      /// Release resources outside run and lifecycle notifications. Safe to repeat.
      [[nodiscard]] core::Result<void, std::string> shutdown();

      EventLoop& eventLoop() noexcept {
        return loop_;
      }

      /// Queue a one-shot callback on the main thread.
      /// @param delay Time relative to the steady clock now.
      /// @param callback Owned callable. Empty callbacks are ignored.
      void scheduleAfter(std::chrono::milliseconds delay, std::function<void()> callback);
      /// @param descriptor Creation options copied or consumed during the call.
      /// @return Borrowed host until closure, shutdown or destruction, or an error string.
      [[nodiscard]] core::Result<WindowUiHost*, std::string> createWindow(
        const platform::WindowDescriptor& descriptor = {});
      /// Create an OS popup or modal child of a live host in this application.
      [[nodiscard]] core::Result<WindowUiHost*, std::string> createChildWindow(WindowUiHost& parent,
        ui::OverlayKind kind,
        platform::WindowDescriptor descriptor = {});

      /// Borrow a live host or return null for an unknown ID.
      [[nodiscard]] WindowUiHost* getWindow(platform::WindowId id) noexcept;
      [[nodiscard]] const WindowUiHost* getWindow(platform::WindowId id) const noexcept;
      /// Snapshot in creation order. Look up each ID again before use.
      [[nodiscard]] std::vector<platform::WindowId> windowIds() const;

      [[nodiscard]] std::size_t windowCount() const noexcept {
        return hosts_.size();
      }

      /// Keyboard focus as of the latest delivered window events.
      [[nodiscard]] WindowUiHost* activeWindow() noexcept {
        return getWindow(active_);
      }

      [[nodiscard]] const WindowUiHost* activeWindow() const noexcept {
        return getWindow(active_);
      }

      /// Queue a cancellable close. False means the ID was unknown.
      bool requestClose(platform::WindowId id) noexcept;

      /// Set the single target of broadcast gamepad input. Zero disables routing.
      void setGamepadTarget(platform::WindowId id) {
        gamepadTarget_ = id;
        gamepad.reset();
      }

      GamepadNavigation gamepad;

      /// Poll and paint until quit or no windows remain. Returns wait or render errors.
      [[nodiscard]] core::Result<void, std::string> run();

    private:
      enum class Phase { Idle, Initializing, Running, RequestingQuit, ShuttingDown };
      struct PhaseGuard {
        Phase& current;
        Phase previous;

        PhaseGuard(Phase& phase, Phase next) : current(phase), previous(std::exchange(phase, next)) {}
        ~PhaseGuard() {
          current = previous;
        }
      };

      bool approveClose(platform::WindowId id);
      core::EventConnection windowEvents_;
      platform::WindowId active_{};
      void releaseResources() noexcept;
      core::Result<void, std::string> runLoop();
      Phase phase_{Phase::Idle};
      bool quitRequested_{};
      platform::WindowId gamepadTarget_{};
      platform::ContextManager manager_;
      EventLoop loop_;
      std::vector<std::unique_ptr<WindowUiHost>> hosts_;
  };
}  // namespace ladybyte::application
