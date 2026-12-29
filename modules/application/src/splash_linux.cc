#include <ladybyte/application/splash.h>
#include <dlfcn.h>
#include <algorithm>
#include <cstdlib>
#include <cstddef>
#include <stdexcept>

namespace ladybyte::application::detail {
  namespace {
    // No compile-time GTK requirement: minimal installations retain SDL fallback.
    struct GtkApi {
      void* lib{};
      bool v4{};
      explicit GtkApi(bool version4):v4(version4) {
        lib=dlopen(v4?"libgtk-4.so.1":"libgtk-3.so.0",RTLD_NOW|RTLD_LOCAL|RTLD_NODELETE);
      }
      ~GtkApi(){if(lib)dlclose(lib);}
      template<class Fn> Fn get(const char* name) const {
        auto fn=reinterpret_cast<Fn>(dlsym(lib,name));
        if(!fn)throw std::runtime_error(name);
        return fn;
      }
      template<class R=void,class... A> R call(const char* name,A... arguments) const {
        return get<R(*)(A...)>(name)(arguments...);
      }
    };
    class GtkSplash final : public NativeStartupSurface {
      std::unique_ptr<GtkApi> api_;
      void *window_{},*progress_{},*label_{},*provider_{},*display_{};
      void pump() {
        for(int i=0;i<32&&api_->call<int>("g_main_context_iteration",static_cast<void*>(nullptr),0);++i){}
      }
      void append(void* box,void* child) {
        if(api_->v4)api_->call("gtk_box_append",box,child);
        else api_->call("gtk_box_pack_start",box,child,0,0,0u);
      }
      void* image(const SplashOptions& options) {
        auto& a=*api_;
        if(a.v4) {
          auto* bytes=a.call<void*>("g_bytes_new",options.image.data(),options.image.size());
          void* error=nullptr;
          void* texture=nullptr;
          try {texture=a.call<void*>("gdk_texture_new_from_bytes",bytes,&error);}
          catch(...) {a.call("g_bytes_unref",bytes);throw;}
          a.call("g_bytes_unref",bytes);
          if(error)a.call("g_error_free",error);
          if(!texture)throw std::runtime_error("GTK texture");
          auto* picture=a.call<void*>("gtk_picture_new_for_paintable",texture);
          a.call("g_object_unref",texture);
          a.call("gtk_widget_set_size_request",picture,160,160);
          return picture;
        }
        auto* loader=a.call<void*>("gdk_pixbuf_loader_new");
        void* error=nullptr;
        bool written=a.call<int>("gdk_pixbuf_loader_write",loader,options.image.data(),options.image.size(),&error);
        if(written)written=a.call<int>("gdk_pixbuf_loader_close",loader,&error);
        if(error)a.call("g_error_free",error);
        auto* source=written?a.call<void*>("gdk_pixbuf_loader_get_pixbuf",loader):nullptr;
        if(!source){a.call("g_object_unref",loader);throw std::runtime_error("GTK image");}
        auto w=a.call<int>("gdk_pixbuf_get_width",source),h=a.call<int>("gdk_pixbuf_get_height",source);
        auto scale=160.0/std::max(w,h);
        auto* scaled=a.call<void*>("gdk_pixbuf_scale_simple",source,std::max(1,int(w*scale)),std::max(1,int(h*scale)),2);
        auto* result=a.call<void*>("gtk_image_new_from_pixbuf",scaled);
        if(scaled)a.call("g_object_unref",scaled);
        a.call("g_object_unref",loader);
        return result;
      }
    public:
      explicit GtkSplash(std::unique_ptr<GtkApi> api):api_(std::move(api)){}
      void open(const SplashOptions& options) {
        auto& a=*api_;
        window_=a.v4?a.call<void*>("gtk_window_new"):a.call<void*>("gtk_window_new",0);
        if(!window_)throw std::runtime_error("GTK window");
        a.call("gtk_window_set_title",window_,"Ladybyte");
        a.call("gtk_window_set_default_size",window_,440,300);
        a.call("gtk_window_set_decorated",window_,0);
        a.call("gtk_window_set_deletable",window_,0);
        a.call("gtk_window_set_resizable",window_,0);
        if(!a.v4)a.call("gtk_window_set_position",window_,1);
        auto* box=a.call<void*>("gtk_box_new",1,16);
        a.call("gtk_widget_set_halign",box,3);
        a.call("gtk_widget_set_valign",box,3);
        if(a.v4)a.call("gtk_window_set_child",window_,box);
        else a.call("gtk_container_add",window_,box);
        if(!options.image.empty())append(box,image(options));
        if(options.progress) {
          progress_=a.call<void*>("gtk_progress_bar_new");
          a.call("gtk_widget_set_size_request",progress_,240,-1);
          a.call("gtk_progress_bar_pulse",progress_);
          append(box,progress_);
        }
        label_=a.call<void*>("gtk_label_new","Loading…");
        append(box,label_);
        char css[256];
        std::snprintf(css,sizeof(css),"window.ladybyte-startup {background-color:#%02x%02x%02x;} window.ladybyte-startup label {color:#%02x%02x%02x;}",
          unsigned(options.background.red),unsigned(options.background.green),unsigned(options.background.blue),
          unsigned(options.foreground.red),unsigned(options.foreground.green),unsigned(options.foreground.blue));
        provider_=a.call<void*>("gtk_css_provider_new");
        if(a.v4) {
          a.call("gtk_widget_add_css_class",window_,"ladybyte-startup");
          a.call("gtk_css_provider_load_from_data",provider_,css,std::ptrdiff_t(-1));
          display_=a.call<void*>("gtk_widget_get_display",window_);
          a.call("gtk_style_context_add_provider_for_display",display_,provider_,600u);
        } else {
          auto* style=a.call<void*>("gtk_widget_get_style_context",window_);
          a.call("gtk_style_context_add_class",style,"ladybyte-startup");
          void* error=nullptr;
          a.call<int>("gtk_css_provider_load_from_data",provider_,css,std::ptrdiff_t(-1),&error);
          if(error)a.call("g_error_free",error);
          display_=a.call<void*>("gdk_screen_get_default");
          a.call("gtk_style_context_add_provider_for_screen",display_,provider_,600u);
          a.call("gtk_widget_show_all",window_);
        }
        a.call("gtk_window_present",window_);
        pump();
      }
      ~GtkSplash() override {
        try {
          auto& a=*api_;
          if(display_&&provider_)a.call(a.v4?"gtk_style_context_remove_provider_for_display":"gtk_style_context_remove_provider_for_screen",display_,provider_);
          if(provider_)a.call("g_object_unref",provider_);
          if(window_)a.call(a.v4?"gtk_window_destroy":"gtk_widget_destroy",window_);
          pump();
        }catch(...){}
      }
      void report(const startup::Update& value) override {
        auto& a=*api_;
        if(progress_) {
          if(value.fraction)a.call("gtk_progress_bar_set_fraction",progress_,*value.fraction);
          else a.call("gtk_progress_bar_pulse",progress_);
        }
        if(!value.message.empty())a.call("gtk_label_set_text",label_,value.message.c_str());
        pump();
      }
    };
  }
  std::unique_ptr<NativeStartupSurface> platformStartupSurface(const SplashOptions& options) {
    if(!std::getenv("DISPLAY")&&!std::getenv("WAYLAND_DISPLAY"))return {};
    // Once a GTK major version initializes, never load the other into that
    // process. Their symbols and type registries cannot coexist safely.
    for(bool v4:{true,false}) {
      auto api=std::make_unique<GtkApi>(v4);
      if(!api->lib)continue;
      try {
        bool ready=v4?api->call<int>("gtk_init_check"):api->call<int>("gtk_init_check",
          static_cast<int*>(nullptr),static_cast<char***>(nullptr));
        if(!ready)return {};
        auto splash=std::make_unique<GtkSplash>(std::move(api));
        splash->open(options);
        return splash;
      } catch(...) {return {};}
    }
    return {};
  }
}
