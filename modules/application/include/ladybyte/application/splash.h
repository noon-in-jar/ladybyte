#pragma once
#include <ladybyte/application.h>
#include <ladybyte/graphics/png.h>
#include <ladybyte/ui/startup.h>

#include <cstdio>
#include <span>

namespace ladybyte::application {
  struct SplashOptions {
    graphics::Color background{255,255,255}, foreground{34,34,34};
    std::span<const unsigned char> image;
    bool progress{true};
  };

  /// A startup surface in an actual SDL host window, before the resource
  /// catalog is mounted. Uses the same window on Android (no extra Activity).
  /// The host must outlive the splash. Finish before mounting the app's root.
  class SdlSplashScreen {
    WindowUiHost* host_{};
    std::weak_ptr<void> lifetime_;
    ui::Panel* root_{};
    ui::Label* message_{};
    ui::ProgressBar* progress_{};
    std::unique_ptr<startup::Session> session_;

    static std::string ink(graphics::Color color) {
      char buffer[32];
      std::snprintf(buffer,sizeof(buffer),"color:#%02x%02x%02x",
        unsigned(color.red),unsigned(color.green),unsigned(color.blue));
      return buffer;
    }
    void render() {
      if(auto result=host_->renderIfNeeded();!result)throw std::runtime_error(result.error());
    }
    bool ownsRoot() const {
      return host_&&!lifetime_.expired()&&host_->ui().rootElement()==root_;
    }
  public:
    SdlSplashScreen(WindowUiHost& host,const SplashOptions& options)
      : host_(&host),lifetime_(host.lifetime()) {
      if(host.ui().rootElement())throw std::logic_error("Splash requires an empty startup window");
      auto root=std::make_unique<ui::Panel>(ui::Orientation::Vertical,12);
      root_=root.get();
      root->setBackground(options.background);
      root->setPadding({24,24,24,24});
      root->createElement<ui::Element>().setBox({.expand=true});
      if(!options.image.empty()) {
        auto decoded=graphics::decodePng(std::as_bytes(options.image));
        if(!decoded)throw std::runtime_error(decoded.error());
        auto& image=root->createElement<ui::Image>();
        image.setSource(std::move(*decoded));
        image.setFit(ui::ImageFit::Contain);
        image.setBox({.limits={{0,0},{160,160}},.align=ui::Align::Center});
      }
      if(options.progress) {
        progress_=&root->createElement<ui::ProgressBar>();
        progress_->setRange(0,1,0.01);
        progress_->setIndeterminate(true);
        progress_->setCss(ink(options.foreground));
        progress_->setBox({.limits={{0,12},{240,12}},.align=ui::Align::Center});
      }
      message_=&root->createElement<ui::Label>("Loading…");
      message_->setCss(ink(options.foreground));
      message_->setBox({.align=ui::Align::Center});
      root->createElement<ui::Element>().setBox({.expand=true});
      host.ui().setRoot(std::move(root));
      try {
        session_=std::make_unique<startup::Session>([this](const startup::Update& value) {
          if(!ownsRoot())return;
          if(progress_) {
            progress_->setIndeterminate(!value.fraction);
            if(value.fraction)progress_->setValue(*value.fraction);
          }
          if(!value.message.empty())message_->setText(value.message);
          render();
        });
        render();
      } catch(...) {
        finish();
        throw;
      }
    }
    SdlSplashScreen(const SdlSplashScreen&)=delete;
    SdlSplashScreen& operator=(const SdlSplashScreen&)=delete;
    ~SdlSplashScreen() { try { finish(); } catch(...) {} }
    void finish() {
      session_.reset();
      if(ownsRoot())host_->ui().setRoot({});
      host_=nullptr;
    }
  };
  /// Independent platform-native presentation. Factory returns null only
  /// when that native startup surface cannot be created on this host.
  class NativeStartupSurface {
  public:
    virtual ~NativeStartupSurface()=default;
    virtual void report(const startup::Update&)=0;
  };
  LB_APPLICATION_API std::unique_ptr<NativeStartupSurface> tryNativeSplash(const SplashOptions&);

  /// Native-first startup controller. SDL is used only if the platform
  /// implementation is unavailable (for example a Linux system without GTK).
  /// Keep this object alive through the first rendered application frame.
  class SplashScreen {
    Application* app_{};
    std::unique_ptr<NativeStartupSurface> native_;
    std::unique_ptr<SdlSplashScreen> fallback_;
    std::unique_ptr<startup::Session> session_;
    WindowUiHost* host_{};
  public:
    SplashScreen(Application& app,const SplashOptions& options):app_(&app) {
      native_=tryNativeSplash(options);
      if(native_) {
        session_=std::make_unique<startup::Session>([this](const startup::Update& value) {
          if(native_)native_->report(value);
        });
      } else {
        auto window=app.createWindow();
        if(!window)throw std::runtime_error(window.error());
        host_=*window;
        fallback_=std::make_unique<SdlSplashScreen>(*host_,options);
      }
    }
    SplashScreen(const SplashScreen&)=delete;
    SplashScreen& operator=(const SplashScreen&)=delete;
    ~SplashScreen(){try{finish();}catch(...){}}
    bool native() const noexcept {return bool(native_);}
    /// Clear the SDL fallback root if necessary, without clearing the
    /// presented pixels. A native splash stays visible during app mount.
    WindowUiHost& prepareWindow() {
      if(fallback_) {fallback_->finish();fallback_.reset();}
      if(!host_) {
        auto window=app_->createWindow();
        if(!window)throw std::runtime_error(window.error());
        host_=*window;
      }
      return *host_;
    }
    void finish() {
      session_.reset();
      if(fallback_) {fallback_->finish();fallback_.reset();}
      native_.reset();
    }
  };

}
