#include "context.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_properties.h>

#include <algorithm>
#include <expected>
#include <utility>

namespace ladybyte::platform::sdl3 {
  core::Result<std::unique_ptr<Context>, Error> Context::create() {
    auto context = std::unique_ptr<Context>(new Context());

    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
      return std::unexpected(
        Error{.code = ErrorCode::InitializationFailed, .message = SDL_GetError()});
    }

    context->initialized_ = true;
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

    const bool configured =
      SDL_SetStringProperty(props, SDL_PROP_WINDOW_CREATE_TITLE_STRING, descriptor.title.c_str())
      && SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, descriptor.width)
      && SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, descriptor.height)
      && SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_HIDDEN_BOOLEAN, !descriptor.visible)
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
      && SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_MODAL_BOOLEAN, descriptor.modal)
      && (!parent
        || SDL_SetPointerProperty(props,
          SDL_PROP_WINDOW_CREATE_PARENT_POINTER,
          parent->nativeHandle()));

    Window::Handle handle(configured ? SDL_CreateWindowWithProperties(props) : nullptr,
      SDL_DestroyWindow);
    SDL_DestroyProperties(props);
    if (!handle) {
      return std::unexpected(Error{ErrorCode::WindowCreationFailed, SDL_GetError()});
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

    eraseWindow(window);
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
      window->requestClose();
      return false;
    }
  }  // namespace

  void Context::processWindowCloseRequests() {
    SDL_PumpEvents();
    SDL_FilterEvents(collectCloseRequest, this);

    // Destroy outside the event filter. Removing a parent can invalidate multiple iterators.
    while (true) {
      auto window = std::ranges::find_if(windows_, [](const auto& entry) {
        return entry.second.closeRequested();
      });
      if (window == windows_.end()) {
        return;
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
