#include <ladybyte/application.h>
#include <ladybyte/platform/clipboard.h>

#include "host_media.h"
#include "host_output.h"
#include "host_display_mode.h"
#include <ladybyte/ui/detail/native_css_color.h>
#include <ladybyte/ui/detail/native_css_scripting.h>
#include <ladybyte/ui/detail/native_css_display.h>

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_dialog.h>
#include <SDL3/SDL_thread.h>
#include <SDL3/SDL_init.h>
#ifdef __ANDROID__
#include <SDL3/SDL_system.h>
#include <jni.h>
#include <unistd.h>
#include <cerrno>
#include <map>
#endif
#include <filesystem>
#include <fstream>
#include <mutex>
#include <limits>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_video.h>

#include <algorithm>
#include <optional>

namespace ladybyte::application {
  using namespace platform;

  namespace {
    struct NativeFile {
      explicit NativeFile(const std::filesystem::path& path) : stream(path,std::ios::binary) {}
      std::ifstream stream;
      std::mutex mutex;
    };
    ui::SelectedFile nativeFileGrant(const char* path) {
      auto source=std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(path)));
      if (!std::filesystem::is_regular_file(source))
        throw std::runtime_error("The selected item is not a regular file");
      auto file=std::make_shared<NativeFile>(source);
      if(!file->stream)throw std::runtime_error("Unable to open the selected file");
      file->stream.seekg(0,std::ios::end);
      const auto end=file->stream.tellg();
      if(end<0)throw std::runtime_error("Unable to read selected file size");
      const auto bytes=static_cast<std::uint64_t>(end);
      file->stream.seekg(0);
      auto name=source.filename().u8string();
      return ui::SelectedFile({std::string(name.begin(),name.end()),{},bytes},
        [file](std::uint64_t offset,std::size_t count,ui::SelectedFile::Completion done){
          ui::SelectedFile::ReadResult result=std::unexpected("Unable to read selected file");
          {
            std::lock_guard lock(file->mutex);
            if(offset<=std::uint64_t(std::numeric_limits<std::streamoff>::max())){
              file->stream.clear();
              file->stream.seekg(static_cast<std::streamoff>(offset));
              if(file->stream){
                ui::SelectedFile::Bytes bytes(count);
                file->stream.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(count));
                if(!file->stream.bad()){
                  bytes.resize(static_cast<std::size_t>(file->stream.gcount()));result=std::move(bytes);
                }
              }
            }
          }
          done(std::move(result));
        });
    }
    struct DialogRequest {
      ui::FileSelectionCompletion callback;
      std::string pattern;
      SDL_DialogFileFilter filter{};
      ui::FileSelectionResult result=std::optional<ui::SelectedFiles>{};
    };
    void SDLCALL deliverDialog(void* raw) {
      std::unique_ptr<DialogRequest> req(static_cast<DialogRequest*>(raw));
      req->callback(std::move(req->result));
    }
    void SDLCALL selectedDialog(void* raw,const char* const* filelist,int) {
      std::unique_ptr<DialogRequest> req(static_cast<DialogRequest*>(raw));
      if (!filelist) req->result=std::unexpected("Platform file chooser failed");
      else if (*filelist) {
        try {
          ui::SelectedFiles files;
          for(auto list=filelist;*list;++list)files.push_back(nativeFileGrant(*list));
          req->result=std::optional<ui::SelectedFiles>(std::move(files));
        } catch(const std::exception&){req->result=std::unexpected("Unable to acquire a read-only selected file grant");}
      }
      auto* release=req.release();
      if (!SDL_RunOnMainThread(deliverDialog,release,false)) delete release;
    }

#ifdef __ANDROID__
    struct AndroidGrant {
      int descriptor=-1;
      ~AndroidGrant(){if(descriptor>=0)::close(descriptor);}
    };
    std::mutex androidFileMutex;
    std::map<int,ui::FileSelectionCompletion> androidFileRequests;
    int androidFileSerial{};
    void deliverAndroid(int request,ui::FileSelectionResult result){
      auto payload=std::make_unique<DialogRequest>();
      {
        std::lock_guard lock(androidFileMutex);
        auto callback=androidFileRequests.extract(request);
        if(callback.empty())return;
        payload->callback=std::move(callback.mapped());
      }
      payload->result=std::move(result);
      auto* raw=payload.release();
      if(!SDL_RunOnMainThread(deliverDialog,raw,false))delete raw;
    }
    void androidChoose(ui::FileSelectionOptions options,ui::FileSelectionCompletion completion){
      auto* env=static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
      if(!env){completion(std::unexpected("Android JNI unavailable"));return;}
      auto activity=static_cast<jobject>(SDL_GetAndroidActivity());
      if(!activity){completion(std::unexpected("Android Activity unavailable"));return;}
      int request;
      {
        std::lock_guard lock(androidFileMutex);
        if(androidFileSerial==INT_MAX){env->DeleteLocalRef(activity);completion(std::unexpected("Picker handles exhausted"));return;}
        request=++androidFileSerial;
        androidFileRequests.emplace(request,std::move(completion));
      }
      jclass cls=env->GetObjectClass(activity);
      auto method=env->GetMethodID(cls,"chooseLadybyteFiles","(ILjava/lang/String;Z)V");
      auto filter=env->NewStringUTF(options.accept.c_str());
      if(method&&filter&&!env->ExceptionCheck())env->CallVoidMethod(activity,method,request,filter,jboolean(options.multiple));
      bool failed=!method||!filter||env->ExceptionCheck();
      if(env->ExceptionCheck())env->ExceptionClear();
      if(filter)env->DeleteLocalRef(filter);
      env->DeleteLocalRef(cls);env->DeleteLocalRef(activity);
      if(failed)deliverAndroid(request,std::unexpected("Android document picker integration unavailable"));
    }
#endif
  }

  GamepadNavigation::GamepadNavigation()
    : buttons{{SDL_GAMEPAD_BUTTON_SOUTH, SDLK_RETURN},
        {SDL_GAMEPAD_BUTTON_EAST, SDLK_ESCAPE},
        {SDL_GAMEPAD_BUTTON_DPAD_UP, SDLK_UP},
        {SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDLK_DOWN},
        {SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDLK_LEFT},
        {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, SDLK_RIGHT}} {
  }

  void GamepadNavigation::reset() {
    held_ = device_ = 0;
    x_ = y_ = 0;
    next_ = Clock::time_point::max();
  }

  bool GamepadNavigation::input(ui::Context& context,
    const PlatformEvent& event,
    Clock::time_point now) {
    if (auto* removed = dynamic_cast<const GamepadRemovedEvent*>(&event)) {
      if (device_ == removed->deviceId) {
        reset();
      }
      return false;
    }
    if (auto* button = dynamic_cast<const GamepadButtonDownEvent*>(&event)) {
      auto it = buttons.find(button->button);
      if (it == buttons.end()) {
        return false;
      }
      reset();
      return context.dispatchEvent(ui::Input{ui::Action::KeyDown, {}, it->second});
    }
    auto* axis = dynamic_cast<const GamepadAxisMotionEvent*>(&event);
    if (!axis || (axis->axis != SDL_GAMEPAD_AXIS_LEFTX && axis->axis != SDL_GAMEPAD_AXIS_LEFTY)) {
      return false;
    }
    if (device_ != axis->deviceId) {
      reset();
      device_ = axis->deviceId;
    }
    (axis->axis == SDL_GAMEPAD_AXIS_LEFTX ? x_ : y_) = axis->value;
    if (std::max(std::abs(x_), std::abs(y_)) <= std::max(0, deadZone)) {
      held_ = 0;
      next_ = Clock::time_point::max();
      return false;
    }
    auto key = std::abs(x_) > std::abs(y_) ? (x_ < 0 ? SDLK_LEFT : SDLK_RIGHT)
                                           : (y_ < 0 ? SDLK_UP : SDLK_DOWN);
    if (key == held_) {
      return false;
    }
    held_ = key;
    next_ = now + delay;
    return context.dispatchEvent(ui::Input{ui::Action::KeyDown, {}, held_});
  }

  bool GamepadNavigation::tick(ui::Context& context, Clock::time_point now) {
    if (!held_ || now < next_) {
      return false;
    }
    next_ = now + std::max(interval, std::chrono::milliseconds{1});
    return context.dispatchEvent(ui::Input{ui::Action::KeyDown, {}, held_, true});
  }

  WindowUiHost::WindowUiHost(Window& window)
    : id_(window.getId()),
      surface_(window),
      windowOutput_(std::make_unique<detail::WindowOutputSampler>()),
      connection_(window.getEventDispatcher().subscribe<PlatformEvent>([this](const auto& e) {
        onEvent(e);
      })) {
    auto* nativeWindow = SDL_GetWindowFromID(static_cast<SDL_WindowID>(id_.value));
    const std::string defaultTitle = nativeWindow && SDL_GetWindowTitle(nativeWindow)
      ? SDL_GetWindowTitle(nativeWindow) : "";
    ui_.onDocumentTitle = [&window, defaultTitle](const std::optional<std::string>& title) {
      if (!window.setTitle(title.value_or(defaultTitle)).has_value())
        throw std::runtime_error("Unable to set document window title");
    };
    ui_.writeClipboard = [](const std::string& value) {
      return clipboard::writeText(value).has_value();
    };
    ui_.readClipboard = [] {
      return clipboard::readText().value_or(std::string{});
    };
    ui_.chooseFiles=[id=id_, alive=lifetime()](ui::FileSelectionOptions options,ui::FileSelectionCompletion completion){
      if(alive.expired())return;
#ifdef __ANDROID__
      androidChoose(std::move(options),std::move(completion));
#else
      auto* window=SDL_GetWindowFromID(static_cast<SDL_WindowID>(id.value));
      if(!window){completion(std::unexpected("Window is no longer available"));return;}
      auto req=std::make_unique<DialogRequest>();
      req->callback=std::move(completion);
      // SDL supports extension patterns, not MIME types. Do not narrow a mixed
      // filter: accept is only a chooser hint, not a content validation rule.
      bool unsupported=false;
      for(std::size_t pos=0;pos<options.accept.size();){
        auto next=options.accept.find(',',pos);
        auto token=options.accept.substr(pos,next==std::string::npos?next:next-pos);
        token.erase(0,token.find_first_not_of(" \t"));
        if(auto end=token.find_last_not_of(" \t");end!=std::string::npos)token.resize(end+1);
        if(token.size()<2||token[0]!='.'||token.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-")!=std::string::npos){unsupported=true;break;}
        if(!req->pattern.empty())req->pattern+=';';
        req->pattern+=token.substr(1);
        if(next==std::string::npos)break;
        pos=next+1;
      }
      bool filtered=!unsupported&&!req->pattern.empty();
      req->filter={"Accepted files",req->pattern.c_str()};
      auto* raw=req.release();
      SDL_ShowOpenFileDialog(selectedDialog,raw,window,filtered?&raw->filter:nullptr,filtered?1:0,nullptr,options.multiple);
#endif
    };
    // This host presents the Cairo/SDL authored CSS pipeline. Set its
    // capability independently of the current window's display facts.
    ui_.setRendererColorCapabilities(ui::detail::nativeCssColorCapabilities());
    // The SDL UI host implements both root scroll axes in its own
    // renderer, including on mobile and software surfaces. This is a
    // fixed UA capability, not a physical display fact, scrollbar
    // visibility, or the current root's opt-in overflow style. Do not
    // resample it on layout or override explicit embedding host facts.
    ui_.setHostOverflowCapabilities({css::MediaOverflowBlock::Scroll,css::MediaOverflowInline::Scroll});
    // The owned native document pipeline never executes document scripts.
    // Set once; a verified explicit host snapshot may replace it.
    ui_.setHostScripting(ui::detail::nativeDocumentScripting());
    // The owned renderer paints a bitmap, not a fixed character-cell
    // terminal. This says nothing about the physical display's scan mode.
    ui_.setHostDisplayCharacteristics(ui::detail::nativeBitmapDisplayCharacteristics());
    ui_.setHostDark(SDL_GetSystemTheme() == SDL_SYSTEM_THEME_DARK);
    detail::refreshHostMedia(ui_);
    detail::refreshWindowOutput(*windowOutput_,ui_,nativeWindow);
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
    detail::refreshWindowDisplayMode(ui_,window);
    int w, h, pw, ph;
    if (!window || !SDL_GetWindowSize(window, &w, &h)
      || !SDL_GetWindowSizeInPixels(window, &pw, &ph) || w <= 0 || h <= 0) {
      return;
    }
    // SDL pointer coordinates are window units. Display scale includes both
    // pixel density and the user's desktop content scale.
    float scale = SDL_GetWindowDisplayScale(window);
    scale_ = scale > 0 ? scale : 1;
    const ui::Size logical{pw / scale_, ph / scale_};
    toLogical_ = {logical.width / w, logical.height / h};
    SDL_Rect safe{0, 0, w, h};
    if (!SDL_GetWindowSafeArea(window, &safe)) safe = {0, 0, w, h};
    auto metrics=ui::detail::viewportFromSafeRect(logical,
      {float(w), float(h)}, float(safe.x), float(safe.y), float(safe.w), float(safe.h));
    metrics.pixelRatio=scale_;
    ui_.setViewportMetrics(metrics);
    ui_.invalidatePaint();
  }

  void WindowUiHost::onEvent(const PlatformEvent& e) {
    using ui::Action;
    if (dynamic_cast<const WindowHiddenEvent*>(&e)||dynamic_cast<const WindowMinimizedEvent*>(&e)) {
      auto* native=SDL_GetWindowFromID(static_cast<SDL_WindowID>(id_.value));
      detail::refreshWindowDisplayMode(ui_,native);
      windowOutput_->reset();
      detail::refreshWindowOutput(*windowOutput_,ui_,native);
    }
    if (dynamic_cast<const WindowFocusLostEvent*>(&e)
      || dynamic_cast<const WindowHiddenEvent*>(&e)) {
      ui_.dispatchEvent(ui::Input{Action::Cancel});
    } else if (dynamic_cast<const WindowThemeChangedEvent*>(&e)) {
      ui_.setHostDark(SDL_GetSystemTheme() == SDL_SYSTEM_THEME_DARK);
    } else if (dynamic_cast<const WindowMouseLeaveEvent*>(&e)) {
      ui_.dispatchEvent(ui::Input{Action::Leave});
    } else if (dynamic_cast<const WindowResizedEvent*>(&e)
      || dynamic_cast<const WindowPixelSizeChangedEvent*>(&e)
      || dynamic_cast<const WindowSafeAreaChangedEvent*>(&e)
      || dynamic_cast<const WindowEnterFullscreenEvent*>(&e)
      || dynamic_cast<const WindowLeaveFullscreenEvent*>(&e)
      || dynamic_cast<const WindowDisplayScaleChangedEvent*>(&e)
      || dynamic_cast<const WindowDisplayChangedEvent*>(&e)
      || dynamic_cast<const WindowExposedEvent*>(&e) || dynamic_cast<const WindowRestoredEvent*>(&e)
      || dynamic_cast<const WindowShownEvent*>(&e)) {
      if(dynamic_cast<const WindowDisplayChangedEvent*>(&e)||
          dynamic_cast<const WindowRestoredEvent*>(&e)||dynamic_cast<const WindowShownEvent*>(&e)) {
        if(auto* changed=dynamic_cast<const WindowDisplayChangedEvent*>(&e))
          windowOutput_->observeDisplayChange(changed->displayId);
        else windowOutput_->reset();
        detail::refreshWindowOutput(*windowOutput_,ui_,SDL_GetWindowFromID(static_cast<SDL_WindowID>(id_.value)));
      }
      syncSize();
    } else if (auto* mouse = dynamic_cast<const MouseEvent*>(&e)) {
      const auto safe = ui_.viewportMetrics().safeArea;
      math::Vec2 p{mouse->x * toLogical_.x - safe.left,
        mouse->y * toLogical_.y - safe.top};
      const bool touch=mouse->mouseId==SDL_TOUCH_MOUSEID;
      auto pointer=[&](ui::Input input) {input.touchPointer=touch;ui_.dispatchEvent(input);};
      if (auto* wheel = dynamic_cast<const MouseWheelEvent*>(mouse)) {
        constexpr float step = 36;
        pointer(
          ui::Input{Action::Wheel, p, 0, false, {}, {wheel->deltaX * step, -wheel->deltaY * step}});
      } else if (dynamic_cast<const MouseMoveEvent*>(mouse)) {
        pointer(ui::Input{Action::Move, p});
      } else if (auto* button = dynamic_cast<const MouseButtonEvent*>(mouse);
        button && button->button == SDL_BUTTON_LEFT) {
        pointer(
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
#ifdef __ANDROID__
      // SDLActivity forwards hardware Back and the Android gesture as AC_BACK.
      // Only a release commits the action; key repeat cannot close the app.
      if (key->keyCode == SDLK_AC_BACK || key->scanCode == SDL_SCANCODE_AC_BACK) {
        if (dynamic_cast<const KeyReleaseEvent*>(key) && !key->repeat) requestBack();
        return;
      }
#endif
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
    detail::refreshHostMedia(ui_);
    auto* nativeWindow=SDL_GetWindowFromID(static_cast<SDL_WindowID>(id_.value));
    detail::refreshWindowOutput(*windowOutput_,ui_,nativeWindow);
    detail::refreshWindowDisplayMode(ui_,nativeWindow);
    ui_.advanceAnimations(std::chrono::steady_clock::now());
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

  Application::~Application() {
    releaseResources();
  }

  core::Result<void, std::string> Application::initialize() {
    if (phase_ == Phase::ShuttingDown) {
      return std::unexpected("Application is shutting down");
    }
    if (isInitialized()) {
      return {};
    }
    PhaseGuard guard(phase_, Phase::Initializing);
    auto result = manager_.initialize();
    if (!result) {
      return std::unexpected(result.error().message);
    }
    if (auto error = loop_.initialize(); !error.empty()) {
      manager_.shutdown();
      return std::unexpected(std::move(error));
    }
    windowEvents_ = manager_.getContext()->getEventDispatcher().subscribe<PlatformEvent>(
      [this](const PlatformEvent& incoming) {
        // A mode change may occur on the same monitor without moving or
        // resizing a window. Invalidate all output snapshots on topology
        // events, including mirrored/reassigned targets, before rendering.
        if(dynamic_cast<const DisplayEvent*>(&incoming)) {
          for(auto& host:hosts_) {
            host->windowOutput_->reset();
            detail::refreshWindowOutput(*host->windowOutput_,host->ui_,
              SDL_GetWindowFromID(static_cast<SDL_WindowID>(host->id_.value)));
          }
          return;
        }
        const auto* window=dynamic_cast<const WindowEvent*>(&incoming);
        if(!window)return;
        const auto& event=*window;
        if (auto* close = dynamic_cast<const WindowCloseRequestedEvent*>(&event)) {
          if (auto* host = getWindow(event.windowId)) {
            host->nativeCloseRequested_ = true;
            close->cancel();  // Native action and descendant vetoes run after polling.
          }
        } else if (dynamic_cast<const WindowFocusGainedEvent*>(&event)) {
          active_ = event.windowId;
        } else if (active_ == event.windowId
          && (dynamic_cast<const WindowFocusLostEvent*>(&event)
            || dynamic_cast<const WindowHiddenEvent*>(&event)
            || dynamic_cast<const WindowMinimizedEvent*>(&event))) {
          active_ = {};
        }
      });
    lifecycle.publish(Initialized{});
    return {};
  }

  void Application::requestQuit() {
    if (quitRequested_ || phase_ == Phase::ShuttingDown) {
      return;
    }
    PhaseGuard guard(phase_, Phase::RequestingQuit);
    quitRequested_ = true;
    lifecycle.publish(QuitRequested{});
  }

  void Application::releaseResources() noexcept {
    phase_ = Phase::ShuttingDown;
    loop_.shutdown();
    setGamepadTarget({});
    windowEvents_.disconnect();
    active_ = {};
    hosts_.clear();
    detail::resetHostMedia();
    manager_.shutdown();
    quitRequested_ = false;
  }

  core::Result<void, std::string> Application::shutdown() {
    if (phase_ != Phase::Idle) {
      return std::unexpected("Cannot shut down during run or lifecycle dispatch");
    }
    PhaseGuard guard(phase_, Phase::ShuttingDown);
    bool initialized = isInitialized();
    releaseResources();
    if (initialized) {
      lifecycle.publish(Shutdown{});
    }
    return {};
  }

  core::Result<WindowUiHost*, std::string> Application::createWindow(
    const WindowDescriptor& descriptor) {
    if (auto init = initialize(); !init) {
      return std::unexpected(init.error());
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
      host->ui().nativeActions.setExitHandler([this] { requestQuit(); });
      host->ui().schedule = [this, owner = host->lifetime()](auto delay, auto callback) {
        loop_.scheduleAfter(delay, std::move(callback), owner);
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
    if (getWindow(parent.id()) != &parent) {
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

  WindowUiHost* Application::getWindow(WindowId id) noexcept {
    for (const auto& host : hosts_) {
      if (host->id() == id) {
        return host.get();
      }
    }
    return nullptr;
  }

  const WindowUiHost* Application::getWindow(WindowId id) const noexcept {
    for (const auto& host : hosts_) {
      if (host->id() == id) {
        return host.get();
      }
    }
    return nullptr;
  }

  std::vector<WindowId> Application::windowIds() const {
    std::vector<WindowId> ids;
    ids.reserve(hosts_.size());
    for (const auto& host : hosts_) {
      ids.push_back(host->id());
    }
    return ids;
  }

  bool Application::requestClose(WindowId id) noexcept {
    auto* host = getWindow(id);
    if (host) {
      host->requestClose();
    }
    return host != nullptr;
  }

  bool Application::approveClose(WindowId id) {
    // Parents precede children. Indexing also covers children added by a listener.
    auto& context = *manager_.getContext();
    for (std::size_t i = 0; i < hosts_.size(); ++i) {
      auto candidate = hosts_[i]->id();
      auto* window = context.getWindow(candidate);
      while (window && window->getId() != id && window->getParent()) {
        window = context.getWindow(*window->getParent());
      }
      if (window && window->getId() == id) {
        WindowClosing event(candidate);
        lifecycle.publish(event);
        hosts_[i]->closeRequested_ = false;
        if (event.cancelled() || quitRequested_) {
          return false;
        }
      }
    }
    return true;
  }

  void Application::scheduleAfter(std::chrono::milliseconds delay, std::function<void()> callback) {
    loop_.scheduleAfter(delay, std::move(callback));
  }

  core::Result<void, std::string> Application::run() {
    if (phase_ != Phase::Idle) {
      return std::unexpected("Cannot run during another run or lifecycle dispatch");
    }
    PhaseGuard guard(phase_, Phase::Running);
    try {
      auto result = runLoop();
      quitRequested_ = false;
      return result;
    } catch (...) {
      quitRequested_ = false;
      throw;
    }
  }

  core::Result<void, std::string> Application::runLoop() {
    if (!isInitialized() || quitRequested_) {
      return {};
    }
    lifecycle.publish(Startup{});
    if (hosts_.empty() || quitRequested_) {
      return {};
    }
    auto& context = *manager_.getContext();
    bool nativeQuit = false;
    auto connection = context.getEventDispatcher().subscribe<QuitEvent>([&](const auto&) {
#ifdef __ANDROID__
      // Android Activity destruction is an OS teardown, not a cancellable Back.
      requestQuit();
#else
      nativeQuit = true;
#endif
    });

    // A native last-window close must not also quit a vetoed run.
    struct QuitHint {
        std::optional<std::string> previous;
        bool restore{};

        QuitHint() {
          if (auto* value = SDL_GetHint(SDL_HINT_QUIT_ON_LAST_WINDOW_CLOSE)) {
            previous = value;
          }
          restore = SDL_GetHintBoolean(SDL_HINT_QUIT_ON_LAST_WINDOW_CLOSE, true)
            && SDL_SetHint(SDL_HINT_QUIT_ON_LAST_WINDOW_CLOSE, "0");
        }

        ~QuitHint() {
          if (restore && previous) {
            SDL_SetHint(SDL_HINT_QUIT_ON_LAST_WINDOW_CLOSE, previous->c_str());
          } else if (restore) {
            SDL_ResetHint(SDL_HINT_QUIT_ON_LAST_WINDOW_CLOSE);
          }
        }
    } hint;

    auto pad = context.getEventDispatcher().subscribe<DeviceEvent>([&](const auto& event) {
      if (auto* host = getWindow(gamepadTarget_)) {
        gamepad.input(host->ui(), event, Clock::now());
      }
    });
    while (!quitRequested_) {
      for (auto& host : hosts_) {
        host->ui().advanceAnimations(Clock::now());
      }
      context.pollEvents();
      if (quitRequested_ || hosts_.empty()) {
        break;
      }
      // Drain native requests outside the platform event dispatcher. User
      // handlers may update retained state, show a modal or queue more work.
      if (std::exchange(nativeQuit, false)) {
        auto* host = activeWindow();
        if (!host && !hosts_.empty()) host = hosts_.front().get();
        if (!host || host->ui().nativeActions.dispatch(ui::NativeAction::Quit)) requestQuit();
      }
      if (quitRequested_) break;
      for (auto id : windowIds()) {
        auto* host = getWindow(id);
        if (!host || quitRequested_) continue;
        if (std::exchange(host->backRequested_, false) && !host->closeRequested_) {
          if (!host->ui().handleNativeBack()
              && host->ui().nativeActions.dispatch(ui::NativeAction::Back)) {
            host->requestClose();
          }
        }
        if (std::exchange(host->nativeCloseRequested_, false) && !host->closeRequested_
            && host->ui().nativeActions.dispatch(ui::NativeAction::Close)) {
          host->requestClose();
        }
      }
      if (quitRequested_) break;
      auto now = Clock::now();
      if (auto* host = getWindow(gamepadTarget_)) {
        gamepad.tick(host->ui(), now);
      } else {
        gamepad.reset();
      }
      if (auto error = loop_.dispatch(quitRequested_); !error.empty()) {
        return std::unexpected(std::move(error));
      }
      if (quitRequested_) {
        break;
      }
      // Listeners may create hosts or close entire subtrees. Retain only IDs across calls.
      std::vector<WindowId> pending;
      for (const auto& host : hosts_) {
        if (host->closeRequested_) {
          pending.push_back(host->id());
        }
      }
      for (auto id : pending) {
        if (quitRequested_) {
          break;
        }
        auto* host = getWindow(id);
        if (!host || !std::exchange(host->closeRequested_, false) || !approveClose(id)) {
          continue;
        }
        if (auto result = context.destroyWindow(id); !result) {
          return std::unexpected(result.error().message);
        }
        std::erase_if(hosts_, [&](const auto& item) {
          return !context.getWindow(item->id());
        });
        if (!activeWindow()) {
          active_ = {};
        }
        if (!getWindow(gamepadTarget_)) {
          setGamepadTarget({});
        }
      }
      if (quitRequested_ || hosts_.empty()) {
        break;
      }
      for (std::size_t i = 0; i < hosts_.size(); ++i) {
        auto* host = hosts_[i].get();
        if (!context.getWindow(host->id())->isVisible()) {
          continue;
        }
        auto result = host->renderIfNeeded();
        if (!result) {
          return std::unexpected(result.error());
        }
      }
      if (quitRequested_) {
        break;
      }
      if (std::ranges::any_of(hosts_, [](const auto& host) {
            return host->closeRequested_ || host->nativeCloseRequested_ || host->backRequested_;
          })) {
        continue;
      }
      // Peek without consuming the next event. Context owns queue dispatch.
      auto deadline = gamepad.deadline();
      for (auto& host : hosts_) {
        if (context.getWindow(host->id())->isVisible()) {
          deadline = std::min(deadline, host->ui().animationDeadline());
        }
      }
      loop_.wait(std::chrono::ceil<std::chrono::milliseconds>(deadline - Clock::now()));
    }
    return {};
  }
}  // namespace ladybyte::application

#ifdef __ANDROID__
extern "C" JNIEXPORT void JNICALL Java_org_ladybyte_LadybyteActivity_selectedFiles(
  JNIEnv* env,jclass,jint request,jint status,jobjectArray names,jobjectArray types,jlongArray sizes,jintArray fds) {
  using namespace ladybyte;
  using namespace ladybyte::application;
  if(status!=1){deliverAndroid(request,status==0?ui::FileSelectionResult(std::optional<ui::SelectedFiles>{}):
    ui::FileSelectionResult(std::unexpected("Android document picker failed")));return;}
  if(!fds){deliverAndroid(request,std::unexpected("Missing file descriptors"));return;}
  const jsize count=env->GetArrayLength(fds);
  auto* descriptors=env->GetIntArrayElements(fds,nullptr);
  if(!descriptors){deliverAndroid(request,std::unexpected("Cannot accept file descriptors"));return;}
  std::vector<std::shared_ptr<AndroidGrant>> grants;
  try {
    grants.reserve(count);
    for(jsize i=0;i<count;++i){
      auto grant=std::make_shared<AndroidGrant>();
      grant->descriptor=descriptors[i];
      descriptors[i]=-1;grants.push_back(std::move(grant));
    }
  } catch(...) {
    for(jsize i=0;i<count;++i)if(descriptors[i]>=0)::close(descriptors[i]);
    env->ReleaseIntArrayElements(fds,descriptors,JNI_ABORT);
    deliverAndroid(request,std::unexpected("Unable to acquire file grants"));return;
  }
  env->ReleaseIntArrayElements(fds,descriptors,JNI_ABORT);
  try {
    if(!names||!types||!sizes||env->GetArrayLength(names)!=count||
       env->GetArrayLength(types)!=count||env->GetArrayLength(sizes)!=count)
      throw std::invalid_argument("Invalid document metadata");
    ui::SelectedFiles files;
    auto readField=[&](jobjectArray field,jsize i){
      auto item=static_cast<jbyteArray>(env->GetObjectArrayElement(field,i));
      if(!item)throw std::invalid_argument("Missing document metadata");
      std::string text(env->GetArrayLength(item),'\0');
      env->GetByteArrayRegion(item,0,text.size(),reinterpret_cast<jbyte*>(text.data()));
      env->DeleteLocalRef(item);
      if(env->ExceptionCheck())throw std::runtime_error("JNI document metadata failed");
      return text;
    };
    for(jsize i=0;i<count;++i){
      jlong size;env->GetLongArrayRegion(sizes,i,1,&size);
      auto grant=grants[i];
      files.emplace_back(ui::SelectedFile::Metadata{readField(names,i),readField(types,i),
          size<0?std::nullopt:std::optional<std::uint64_t>(size)},
        [grant](std::uint64_t offset,std::size_t count,ui::SelectedFile::Completion done){
          if(offset>std::uint64_t(INT64_MAX)){done(std::unexpected("Invalid document offset"));return;}
          ui::SelectedFile::Bytes bytes(count);
          ssize_t n;
          do { n=pread64(grant->descriptor,bytes.data(),count,static_cast<off64_t>(offset)); } while(n<0&&errno==EINTR);
          if(n<0){done(std::unexpected("Document provider does not support this read"));return;}
          bytes.resize(n);done(std::move(bytes));
        });
    }
    deliverAndroid(request,std::optional<ui::SelectedFiles>(std::move(files)));
  } catch(...) {
    if(env->ExceptionCheck())env->ExceptionClear();
    deliverAndroid(request,std::unexpected("Unable to acquire Android document grant"));
  }
}
#endif
