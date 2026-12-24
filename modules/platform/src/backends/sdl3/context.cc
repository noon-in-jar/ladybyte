#include "context.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_properties.h>

#include <algorithm>
#include <expected>
#include <string_view>
#include <utility>
#include <vector>

namespace ladybyte::platform::sdl3 {
  namespace {
    // All SDL video contexts share one event queue on the main thread.
    std::vector<std::weak_ptr<Context>> contexts;
    bool pumping = false;

    struct PumpGuard {
        PumpGuard() {
          pumping = true;
        }

        ~PumpGuard() {
          pumping = false;
        }
    };
  }  // namespace

  core::Result<std::shared_ptr<Context>, Error> Context::create() {
    auto context = std::shared_ptr<Context>(new Context());

    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
      return std::unexpected(
        Error{.code = ErrorCode::InitializationFailed, .message = SDL_GetError()});
    }

    context->initialized_ = true;
    std::erase_if(contexts, [](const auto& entry) {
      return entry.expired();
    });
    contexts.push_back(context);
    return context;
  }

  Context::~Context() {
    while (!windows_.empty()) {
      eraseWindow(windows_.begin());
    }
    if (initialized_) {
      SDL_QuitSubSystem(SDL_INIT_VIDEO);
    }
  }

  core::Result<WindowId, Error> Context::createWindow(const WindowDescriptor& descriptor) {
    const bool popup = descriptor.role == WindowRole::Popup;
    const bool utility = descriptor.role == WindowRole::Utility;
    if (descriptor.width <= 0 || descriptor.height <= 0 || descriptor.title.contains('\0')
      || (!popup && !utility && descriptor.role != WindowRole::Normal)
      || ((popup || descriptor.modal) && !descriptor.parent) || (popup && descriptor.modal)) {
      return std::unexpected(Error{ErrorCode::InvalidWindowDescriptor,
        "Invalid window dimensions, title, role or parent configuration."});
    }

    Window* parent = descriptor.parent ? getWindow(*descriptor.parent) : nullptr;
    if (descriptor.parent && !parent) {
      return std::unexpected(Error{ErrorCode::WindowNotFound, "Parent window not found."});
    }

    const auto props = SDL_CreateProperties();
    if (!props) {
      return std::unexpected(Error{ErrorCode::WindowCreationFailed, SDL_GetError()});
    }

    // Cocoa can send a visibility callback from addChildWindow before SDL has
    // installed its native window data. Attach modal dialogs after creation.
    const char* driver = SDL_GetCurrentVideoDriver();
    const bool deferModal =
      descriptor.modal && !utility && driver && std::string_view(driver) == "cocoa";

    const bool configured =
      SDL_SetStringProperty(props, SDL_PROP_WINDOW_CREATE_TITLE_STRING, descriptor.title.c_str())
      && SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, descriptor.width)
      && SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, descriptor.height)
      && SDL_SetBooleanProperty(props,
        SDL_PROP_WINDOW_CREATE_HIDDEN_BOOLEAN,
        deferModal || !descriptor.visible)
      && SDL_SetBooleanProperty(props,
        SDL_PROP_WINDOW_CREATE_RESIZABLE_BOOLEAN,
        descriptor.resizeable)
      && SDL_SetBooleanProperty(props,
        SDL_PROP_WINDOW_CREATE_BORDERLESS_BOOLEAN,
        !descriptor.decorated)
      && SDL_SetBooleanProperty(props,
        SDL_PROP_WINDOW_CREATE_HIGH_PIXEL_DENSITY_BOOLEAN,
        descriptor.highPixelDensity)
      && SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_UTILITY_BOOLEAN, utility)
      && SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_MENU_BOOLEAN, popup)
      && SDL_SetBooleanProperty(props,
        SDL_PROP_WINDOW_CREATE_MODAL_BOOLEAN,
        descriptor.modal && !deferModal)
      && (!parent || deferModal
        || SDL_SetPointerProperty(props,
          SDL_PROP_WINDOW_CREATE_PARENT_POINTER,
          parent->nativeHandle()));

    Window::Handle handle(configured ? SDL_CreateWindowWithProperties(props) : nullptr,
      SDL_DestroyWindow);
    SDL_DestroyProperties(props);
    if (!handle) {
      return std::unexpected(Error{ErrorCode::WindowCreationFailed, SDL_GetError()});
    }

    if (deferModal) {
      if (!SDL_SetWindowParent(handle.get(), parent->nativeHandle())
        || (!descriptor.visible && !SDL_HideWindow(handle.get()))
        || !SDL_SetWindowModal(handle.get(), true)
        || (descriptor.visible && !SDL_ShowWindow(handle.get()))) {
        return std::unexpected(Error{ErrorCode::WindowCreationFailed, SDL_GetError()});
      }
    }

    const WindowId id{SDL_GetWindowID(handle.get())};
    windows_.try_emplace(id, std::move(handle), descriptor.parent);
    return id;
  }

  core::Result<void, Error> Context::destroyWindow(WindowId id) {
    auto window = windows_.find(id);
    if (window == windows_.end()) {
      return std::unexpected(Error{ErrorCode::WindowNotFound, "Window not found."});
    }

    // Keep borrowed window pointers and their dispatchers alive through callbacks.
    if (pumping) {
      window->second.requestClose();
    } else {
      eraseWindow(window);
    }
    return {};
  }

  namespace {
    bool SDLCALL collectCloseRequest(void* userdata, SDL_Event* event) noexcept {
      if (event->type != SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
        return true;
      }

      auto* context = static_cast<Context*>(userdata);
      auto* window = context->getWindow(WindowId{event->window.windowID});
      if (!window) {
        return true;  // Another context may own this window.
      }
      window->collectNativeClose(event->window.timestamp);
      return false;
    }
  }  // namespace

  Context::Participants Context::activeContexts() {
    Participants active;
    for (const auto& entry : contexts) {
      if (auto context = entry.lock()) {
        active.push_back(std::move(context));
      }
    }
    return active;
  }

  void Context::pollEvents() {
    if (pumping) {
      return;
    }
    PumpGuard guard;
    // Keep callbacks safe even when they shut down their own manager.
    const auto active = activeContexts();
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
      translateEvent(event, active);
    }
    for (const auto& context : active) {
      // Snapshot before dispatch so listeners can safely change decoration again.
      std::vector<Window::Change> pending;
      for (auto& [id, window] : context->windows_) {
        window.updateInsets();
        for (auto& change : window.changes_) {
          pending.push_back(std::move(change));
        }
        window.changes_.clear();
      }
      for (const auto& change : pending) {
        std::visit([&](const auto& event) { context->deliverEvent(event); }, change);
      }
      context->closeRequestedWindows();
    }
  }

  void Context::routeEvent(const PlatformEvent& event, const Participants& active) {
    for (const auto& context : active) {
      if (event.windowId.value == 0) {
        context->deliverEvent(event);
      } else if (context->getWindow(event.windowId)) {
        context->deliverEvent(event);
        return;
      } else if (event.nativeType == SDL_EVENT_WINDOW_DESTROYED) {
        // SDL reports destruction after the original window has left the registry.
        context->getEventDispatcher().publish(event);
      }
    }
  }

  void Context::deliverEvent(const PlatformEvent& event) {
    if (event.windowId.value != 0) {
      auto* window = getWindow(event.windowId);
      getEventDispatcher().publish(event);
      window->getEventDispatcher().publish(event);
      if (auto* close = dynamic_cast<const WindowCloseRequestedEvent*>(&event);
        close && !close->cancelled()) {
        window->requestClose();
      }
      return;
    }

    // Windows created by a listener should only see subsequent broadcasts.
    std::vector<WindowId> recipients;
    for (const auto& entry : windows_) {
      recipients.push_back(entry.first);
    }
    getEventDispatcher().publish(event);
    for (const auto id : recipients) {
      getWindow(id)->getEventDispatcher().publish(event);
      if (event.nativeType == SDL_EVENT_SYSTEM_THEME_CHANGED) {
        WindowThemeChangedEvent theme;
        theme.timestampNs = event.timestampNs;
        theme.nativeType = event.nativeType;
        theme.windowId = id;
        deliverEvent(theme);
      }
    }
  }

  void Context::processWindowCloseRequests() {
    if (pumping) {
      return;
    }
    PumpGuard guard;
    const auto active = activeContexts();
    SDL_PumpEvents();
    SDL_FilterEvents(collectCloseRequest, this);

    for (const auto& context : active) {
      if (context.get() == this) {
        context->closeRequestedWindows();
        break;
      }
    }
  }

  void Context::closeRequestedWindows() {
    // Destroy outside the event filter. Removing a parent can invalidate multiple iterators.
    while (true) {
      auto window = std::ranges::find_if(windows_, [](const auto& entry) {
        return entry.second.closeRequested();
      });
      if (window == windows_.end()) {
        return;
      }
      // The close-only filter cannot invoke application code inside SDL's queue lock.
      if (auto timestamp = window->second.closeTimestamp()) {
        window->second.closeTimestamp_.reset();
        WindowCloseRequestedEvent event;
        event.timestampNs = *timestamp;
        event.nativeType = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
        event.windowId = window->first;
        deliverEvent(event);
        continue;
      }
      eraseWindow(window);
    }
  }

  void Context::eraseWindow(std::map<WindowId, Window>::iterator window) noexcept {
    const auto id = window->first;
    // SDL destroys descendants with their parent. Release our child handles first.
    while (true) {
      auto child = std::ranges::find_if(windows_, [id](const auto& entry) {
        return entry.second.getParent() == id;
      });
      if (child == windows_.end()) {
        break;
      }
      eraseWindow(child);
    }
    windows_.erase(window);
  }

  Window* Context::getWindow(WindowId id) noexcept {
    auto it = windows_.find(id);
    return it == windows_.end() ? nullptr : &it->second;
  }

  const Window* Context::getWindow(WindowId id) const noexcept {
    auto it = windows_.find(id);
    return it == windows_.end() ? nullptr : &it->second;
  }
}  // namespace ladybyte::platform::sdl3
