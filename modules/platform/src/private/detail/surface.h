/// @file
/// @brief Private native surface, wait and frame scheduling interfaces.
#pragma once
#include <ladybyte/core/types.h>
#include <ladybyte/platform/execution.h>

#include <functional>
#include <map>
#include <span>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include <detail/display.h>
#include <detail/identity_allocator.h>

namespace ladybyte::platform::detail {
struct LinuxConnection;

/// @brief Own backend resources for one window on the UI thread.
struct Surface {
  /// @brief Record the selected backend for the surface lifetime.
  explicit Surface(WindowBackend type) : backend(type) {}

  /// @brief Release native resources after detaching from the sink.
  virtual ~Surface() = default;
  /// @brief Check local lifetime after shared native collection.
  virtual bool maintain() = 0;

  virtual bool takeRedraw() { return false; }

  virtual bool perform(WindowAction) { return false; }

  /// @brief Consume a validated, tightly packed frame without retaining
  /// caller memory.
  virtual Presentation present(PixelBuffer) {
    return Presentation::unsupported;
  }

  /// @brief Borrow headless storage when available.
  virtual PixelBuffer framebuffer() const { return {}; }

  /// @brief Non-owning listener for repaint requests.
  std::weak_ptr<std::function<void()>> redraw;

  /// @brief Deliver a repaint request to a live listener.
  void requestRedraw() {
    if (auto fn = redraw.lock()) {
      (*fn)();
    }
  }

  // Native paint notification. The legacy redraw bridge may run on
  // an OS callback stack, so contain user exceptions at this boundary.
  void notifyRedraw() noexcept;
  const WindowBackend backend;
  EventQueue *sink{};
  WindowId id{};
  SurfaceId presentation{};

  struct Contact {
    TouchId id;
    Point position;
  };

  std::map<std::tuple<DeviceId, core::u64, core::i64>, Contact> contacts;
  std::optional<Point> previous;
  bool closeRequested{};
  Context *context{};
  Context *owner{};

#ifdef LADYBYTE_MACOS
  DisplayId syncDesktopDisplays(core::u64 current) {
    bool synchronized{};
    return owner ? owner->syncDesktopDisplays(current, synchronized) : DisplayId{};
  }
#endif

  DisplayId syncDisplays(std::span<const core::u64> native, core::u64 current) {
    return owner ? owner->syncDisplays(backend, native, current) : DisplayId{};
  }

  /// @brief Publish an owned payload tagged with this window and source
  /// device.
  bool emit(Payload payload, DeviceId device = {}) {
    if (!sink) {
      return false;
    }
    Event event{std::move(payload), {id, device}};
    if (auto *created = std::get_if<SurfaceCreated>(&event.payload)) {
      if (presentation) {
        return false;
      }
      presentation = allocateIdentity<SurfaceId>();
      if (!presentation) {
        return false;
      }
      created->surface = event.metadata.surface = presentation;
    } else if (auto *destroyed =
                   std::get_if<SurfaceDestroyed>(&event.payload)) {
      if (!presentation) {
        return false;
      }
      destroyed->surface = event.metadata.surface =
          std::exchange(presentation, {});
      contacts.clear();
    } else if (auto *resized = std::get_if<SurfaceResized>(&event.payload)) {
      if (!presentation) {
        return false;
      }
      resized->surface = event.metadata.surface = presentation;
    } else if (event.is<FramebufferResized>()) {
      event.metadata.surface = presentation;
    }
    if (context && (category(event) == Category::Application ||
                    event.is<DisplayConfigurationChanged>())) {
      if (!context->isGlobalSource(*this)) {
        return true;
      }
      event.metadata.window = {};
    }
    const auto result = sink->publish(std::move(event));
    return result == Publication::Published || result == Publication::Merged;
  }

  // Native contact numbers are scoped to a window and input source.
  template <typename Phase>
  bool emitTouch(core::i64 native, Point position, DeviceId device = {},
                 core::u64 source = 0) {
    if (!sink) {
      return false;
    }
    const auto key = std::tuple{device, source, native};
    if constexpr (std::is_same_v<Phase, TouchStarted>) {
      if (contacts.contains(key)) {
        return false;
      }
      const auto touch = allocateIdentity<TouchId>();
      if (!touch) {
        return false;
      }
      contacts.emplace(key, Contact{touch, position});
      if (emit(Phase{touch, position}, device)) {
        return true;
      }
      contacts.erase(key);
      return false;
    } else {
      const auto contact = contacts.find(key);
      if (contact == contacts.end()) {
        return false;
      }
      const auto touch = contact->second.id;
      if constexpr (std::is_same_v<Phase, TouchMoved>) {
        contact->second.position = position;
      } else {
        contacts.erase(contact);
      }
      return emit(Phase{touch, position}, device);
    }
  }

  void cancelContacts(DeviceId device = {}) {
    for (auto it = contacts.begin(); it != contacts.end();) {
      const auto source = std::get<0>(it->first);
      if (device && device != source) {
        ++it;
        continue;
      }
      const auto [id, position] = it->second;
      it = contacts.erase(it);
      emit(TouchCancelled{id, position}, source);
    }
  }

  /// @brief Queue at most one close request. True defers native
  /// destruction.
  bool requestClose() {
    if (!sink) {
      return false;
    }
    if (!closeRequested) {
      closeRequested = emit(WindowCloseRequested{});
    }
    return true;
  }

  /// @brief Compute movement from the last position in logical content
  /// units.
  void motion(Point point, DeviceId device = {}) {
    auto last = previous.value_or(point);
    previous = point;
    emit(MouseMoved{point, {point.x - last.x, point.y - last.y}}, device);
  }

  /// @brief Report features currently usable by this surface.
  virtual PlatformCapabilities features() const {
    return capabilities(backend);
  }

  /// @brief Return whether a native or simulated surface exists.
  virtual bool available() const { return true; }

  /// @brief Install optional listeners once the application sink is
  /// bound.
  virtual void attached() {}

  /// @brief Request keyboard visibility. Unsupported implementations
  /// return false.
  virtual bool keyboardVisible(bool) { return false; }

  virtual LinuxConnection *connection() const { return nullptr; }
};

/// @brief Register a host callback that returns false to stop. Null
/// indicates unsupported scheduling.
std::unique_ptr<FrameDriver> schedule(std::function<bool()>);

/// @brief Combine native readiness and producer notifications.
struct Waiter : WakeTarget {
  /// @brief Wait on native readiness, a wake signal or a deadline.
  /// @pre At most the Context's X11 and Wayland connections are passed.
  virtual EventLoopResult wait(Nanoseconds, std::span<LinuxConnection *>) = 0;
};

/// @brief Create a platform wait bridge or return null if unavailable.
std::shared_ptr<Waiter> createWaiter();
#if defined(LADYBYTE_WINDOWS) || defined(LADYBYTE_MACOS)
// Returns true if the desktop pump consumed a native quit request.
bool pollDesktop();
#endif
#ifdef LADYBYTE_MACOS
std::shared_ptr<void> installDesktopEvents(EventQueue &queue,
                                           std::function<void()> displayChanged,
                                           bool &displayObserverAvailable);
#endif
#ifdef LADYBYTE_WINDOWS
std::shared_ptr<void>
installDisplayNotifications(std::function<void()> onChange,
                            bool &observerAvailable);
#endif
#ifdef LADYBYTE_IOS
std::shared_ptr<void>
installHostedDisplayNotifications(std::function<void()> onChange,
                                  bool &observerAvailable);
#endif
/// @brief Simulate a window without a graphical connection.
struct Headless final : Surface {
  /// @brief Owned bytes of the most recently presented frame.
  std::vector<core::Byte> pixels;
  /// @brief Current view into the owned pixel bytes.
  PixelBuffer frame{};

  /// @brief Copy the submitted rows into headless storage.
  Presentation present(PixelBuffer p) override {
    pixels.assign(p.bytes.begin(), p.bytes.end());
    frame = p;
    frame.bytes = pixels;
    return Presentation::presented;
  }

  /// @brief Borrow the last copied frame.
  PixelBuffer framebuffer() const override { return frame; }

  /// @brief Select the headless backend.
  Headless() : Surface(WindowBackend::Headless) {}

  /// @brief Remain open until explicitly closed by the application.
  bool maintain() override { return true; }
};

using Owned = std::unique_ptr<Surface>;
/// @brief Open the target system's native surface or return null.
#ifdef LADYBYTE_WINDOWS
Owned createNative(const WindowConfig &, unsigned &rawInputUsers);
#else
Owned createNative(const WindowConfig &);
#endif
/// @brief Connect to a Wayland compositor and create an xdg-shell surface.
std::unique_ptr<LinuxConnection> connectWayland();
Owned createWayland(LinuxConnection &, const WindowConfig &);
/// @brief Open an X display and create a managed window.
std::unique_ptr<LinuxConnection> connectX11();
Owned createX11(LinuxConnection &, const WindowConfig &);

} // namespace ladybyte::platform::detail
