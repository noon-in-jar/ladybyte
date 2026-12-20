#include <ladybyte/application.h>

#include <SDL3/SDL_clipboard.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_video.h>

#include <algorithm>
#include <climits>

namespace ladybyte::application {
  using namespace platform;

  WindowUiHost::WindowUiHost(Window& window)
    : id_(window.getId()),
      surface_(window),
      connection_(window.getEventDispatcher().subscribe<PlatformEvent>([this](const auto& e) {
        onEvent(e);
      })) {
    ui_.writeClipboard = [](const std::string& value) {
      return SDL_SetClipboardText(value.c_str());
    };
    ui_.readClipboard = [] {
      std::unique_ptr<char, decltype(&SDL_free)> value(SDL_GetClipboardText(), SDL_free);
      return value ? std::string(value.get()) : std::string{};
    };
    syncSize();
  }

  WindowUiHost::~WindowUiHost() {
    if (typing_) {
      if (auto* window = SDL_GetWindowFromID(static_cast<SDL_WindowID>(id_.value))) {
        SDL_StopTextInput(window);
      }
    }
  }

  void WindowUiHost::syncSize() {
    auto* window = SDL_GetWindowFromID(static_cast<SDL_WindowID>(id_.value));
    int w, h, pw, ph;
    if (!window || !SDL_GetWindowSize(window, &w, &h)
      || !SDL_GetWindowSizeInPixels(window, &pw, &ph) || w <= 0 || h <= 0) {
      return;
    }
    // SDL pointer coordinates are window units. Display scale includes both
    // pixel density and the user's desktop content scale.
    float scale = SDL_GetWindowDisplayScale(window);
    scale_ = scale > 0 ? scale : 1;
    ui_.resize({pw / scale_, ph / scale_});
    toLogical_ = {pw / scale_ / w, ph / scale_ / h};
    ui_.invalidatePaint();
  }

  void WindowUiHost::onEvent(const PlatformEvent& e) {
    using ui::Action;
    if (dynamic_cast<const WindowFocusLostEvent*>(&e)
      || dynamic_cast<const WindowHiddenEvent*>(&e)) {
      ui_.dispatchEvent(ui::Input{Action::Cancel});
    } else if (dynamic_cast<const WindowMouseLeaveEvent*>(&e)) {
      ui_.dispatchEvent(ui::Input{Action::Leave});
    } else if (dynamic_cast<const WindowResizedEvent*>(&e)
      || dynamic_cast<const WindowPixelSizeChangedEvent*>(&e)
      || dynamic_cast<const WindowDisplayScaleChangedEvent*>(&e)
      || dynamic_cast<const WindowDisplayChangedEvent*>(&e)
      || dynamic_cast<const WindowExposedEvent*>(&e) || dynamic_cast<const WindowRestoredEvent*>(&e)
      || dynamic_cast<const WindowShownEvent*>(&e)) {
      syncSize();
    } else if (auto* mouse = dynamic_cast<const MouseEvent*>(&e)) {
      math::Vec2 p{mouse->x * toLogical_.x, mouse->y * toLogical_.y};
      if (auto* wheel = dynamic_cast<const MouseWheelEvent*>(mouse)) {
        constexpr float step = 36;
        ui_.dispatchEvent(
          ui::Input{Action::Wheel, p, 0, false, {}, {wheel->deltaX * step, -wheel->deltaY * step}});
      } else if (dynamic_cast<const MouseMoveEvent*>(mouse)) {
        ui_.dispatchEvent(ui::Input{Action::Move, p});
      } else if (auto* button = dynamic_cast<const MouseButtonEvent*>(mouse);
        button && button->button == SDL_BUTTON_LEFT) {
        ui_.dispatchEvent(
          ui::Input{dynamic_cast<const MouseButtonPressEvent*>(button) ? Action::Down : Action::Up,
            p});
      }
    } else if (auto* committed = dynamic_cast<const TextInputEvent*>(&e)) {
      ui::Input input{Action::Text};
      input.text = committed->text;
      ui_.dispatchEvent(input);
    } else if (auto* editing = dynamic_cast<const TextEditingEvent*>(&e)) {
      ui::Input input{Action::Composition};
      input.text = editing->text;
      ui_.dispatchEvent(input);
    } else if (auto* key = dynamic_cast<const KeyEvent*>(&e)) {
      ui_.dispatchEvent(
        ui::Input{dynamic_cast<const KeyPressEvent*>(key) ? Action::KeyDown : Action::KeyUp,
          {},
          key->keyCode,
          key->repeat,
          {.ctrl = bool(key->modifiers & SDL_KMOD_CTRL),
            .shift = bool(key->modifiers & SDL_KMOD_SHIFT),
            .alt = bool(key->modifiers & SDL_KMOD_ALT),
            .meta = bool(key->modifiers & SDL_KMOD_GUI)}});
    }
  }

  core::Result<bool, std::string> WindowUiHost::renderIfNeeded() {
    ui_.update();
    auto* field = dynamic_cast<ui::TextInput*>(ui_.focusManager().focused());
    bool wantsText = field && field->editable();
    if (wantsText || typing_) {
      auto* window = SDL_GetWindowFromID(static_cast<SDL_WindowID>(id_.value));
      if (!window) {
        return std::unexpected(SDL_GetError());
      }
      if (wantsText && !SDL_TextInputActive(window)) {
        if (!SDL_StartTextInput(window)) {
          return std::unexpected(SDL_GetError());
        }
        typing_ = true;
      } else if (!wantsText && typing_) {
        if (!SDL_StopTextInput(window)) {
          return std::unexpected(SDL_GetError());
        }
        typing_ = false;
      }
    }
    if (!ui_.needsRedraw()) {
      return false;
    }
    graphics::DisplayList list;
    graphics::Canvas canvas(list);
    ui_.paint(canvas);
    auto frame = graphics::CairoRenderer{}.render(list, surface_, scale_);
    if (frame) {
      frame = surface_.present();
    }
    if (!frame) {
      ui_.invalidatePaint();
      return std::unexpected(frame.error().message);
    }
    return true;
  }

  core::Result<WindowUiHost*, std::string> Application::createWindow(
    const WindowDescriptor& descriptor) {
    if (!manager_.isInitialized()) {
      auto init = manager_.initialize();
      if (!init) {
        return std::unexpected(init.error().message);
      }
    }
    auto& context = *manager_.getContext();
    auto id = context.createWindow(descriptor);
    if (!id) {
      return std::unexpected(id.error().message);
    }
    // Some video drivers create an ordinary child even when modality was requested.
    if (descriptor.modal || descriptor.role == WindowRole::Popup) {
      auto* window = SDL_GetWindowFromID(static_cast<SDL_WindowID>(id->value));
      auto required = descriptor.modal ? SDL_WINDOW_MODAL : SDL_WINDOW_POPUP_MENU;
      if (!window || !(SDL_GetWindowFlags(window) & required)) {
        (void)context.destroyWindow(*id);
        return std::unexpected(
          descriptor.modal ? "Native modality unavailable" : "Native popup unavailable");
      }
    }
    try {
      auto host = std::make_unique<WindowUiHost>(*context.getWindow(*id));
      host->ui().schedule = [this](auto delay, auto callback) {
        scheduleAfter(delay, std::move(callback));
      };
      hosts_.push_back(std::move(host));
    } catch (...) {
      (void)context.destroyWindow(*id);
      throw;
    }
    return hosts_.back().get();
  }

  core::Result<WindowUiHost*, std::string> Application::createChildWindow(WindowUiHost& parent,
    ui::OverlayKind kind,
    WindowDescriptor descriptor) {
    if (!std::ranges::any_of(hosts_, [&](const auto& host) {
          return host.get() == &parent;
        })) {
      return std::unexpected("Parent window belongs to another application");
    }
    descriptor.parent = parent.id();
    descriptor.modal = kind == ui::OverlayKind::Modal;
    descriptor.role = descriptor.modal ? WindowRole::Normal : WindowRole::Popup;
    if (!descriptor.modal) {
      descriptor.resizeable = false;
      descriptor.decorated = false;
    }
    return createWindow(descriptor);
  }

  void Application::scheduleAfter(std::chrono::milliseconds delay, std::function<void()> callback) {
    if (callback) {
      timers_.emplace(Clock::now() + delay, std::move(callback));
    }
  }

  core::Result<void, std::string> Application::run() {
    if (hosts_.empty()) {
      return {};
    }
    auto& context = *manager_.getContext();
    bool quit = false;
    auto connection = context.getEventDispatcher().subscribe<QuitEvent>([&](const auto&) {
      quit = true;
    });
    while (!quit) {
      context.pollEvents();
      std::erase_if(hosts_, [&](auto& host) {
        return !context.getWindow(host->id());
      });
      if (quit || hosts_.empty()) {
        break;
      }
      auto now = Clock::now();
      while (!timers_.empty() && timers_.begin()->first <= now) {
        auto timer = timers_.extract(timers_.begin());
        timer.mapped()();
      }
      bool closing = false;
      for (auto& host : hosts_) {
        if (host->closeRequested_) {
          context.getWindow(host->id())->requestClose();
          closing = true;
        }
      }
      if (closing) {
        continue;
      }
      for (auto& host : hosts_) {
        if (!context.getWindow(host->id())->isVisible()) {
          continue;
        }
        auto result = host->renderIfNeeded();
        if (!result) {
          return std::unexpected(result.error());
        }
      }
      // Peek without consuming the next event. Context owns queue dispatch.
      if (timers_.empty()) {
        if (!SDL_WaitEvent(nullptr)) {
          return std::unexpected(SDL_GetError());
        }
      } else {
        auto delay =
          std::chrono::ceil<std::chrono::milliseconds>(timers_.begin()->first - Clock::now());
        if (delay.count() > 0) {
          SDL_WaitEventTimeout(nullptr,
            static_cast<int>(std::min<long long>(delay.count(), INT_MAX)));
        }
      }
    }
    return {};
  }
}  // namespace ladybyte::application
