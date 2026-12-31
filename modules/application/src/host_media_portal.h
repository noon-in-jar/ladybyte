#pragma once
#include <dlfcn.h>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <stdexcept>

namespace ladybyte::application::detail::portal {
  // The Settings portal is optional. Reuse an installed GIO runtime
  // without introducing a compile-time or mandatory desktop dependency.
  struct Connection;
  struct Variant;
  struct VariantType;
  struct Cancellable;
  struct Error;

  struct Gio {
    struct CloseLibrary { void operator()(void* lib) const { if(lib)dlclose(lib); } };
    // GIO may retain process-wide I/O workers. Do not unload executable
    // code that could still belong to those workers after a host closes.
    std::unique_ptr<void,CloseLibrary> library{dlopen("libgio-2.0.so.0",RTLD_NOW|RTLD_LOCAL
#ifdef RTLD_NODELETE
      |RTLD_NODELETE
#endif
    )};
    template<class T> T symbol(const char* name) {
      if(auto fn=dlsym(library.get(),name))return reinterpret_cast<T>(fn);
      throw std::runtime_error(name);
    }
    Connection* (*bus)(int,Cancellable*,Error**);
    Variant* (*call)(Connection*,const char*,const char*,const char*,const char*,
      Variant*,const VariantType*,int,int,Cancellable*,Error**);
    Variant* (*makeVariant)(const char*,...);
    const char* (*type)(Variant*);
    Variant* (*child)(Variant*,std::size_t);
    Variant* (*unwrap)(Variant*);
    std::uint32_t (*uint32)(Variant*);
    void (*unrefVariant)(Variant*);
    void (*unrefObject)(void*);
    Cancellable* (*makeCancellable)();
    void (*cancel)(Cancellable*);

    Gio() {
      if(!library)throw std::runtime_error("GIO unavailable");
      bus=symbol<decltype(bus)>("g_bus_get_sync");
      call=symbol<decltype(call)>("g_dbus_connection_call_sync");
      makeVariant=symbol<decltype(makeVariant)>("g_variant_new");
      type=symbol<decltype(type)>("g_variant_get_type_string");
      child=symbol<decltype(child)>("g_variant_get_child_value");
      unwrap=symbol<decltype(unwrap)>("g_variant_get_variant");
      uint32=symbol<decltype(uint32)>("g_variant_get_uint32");
      unrefVariant=symbol<decltype(unrefVariant)>("g_variant_unref");
      unrefObject=symbol<decltype(unrefObject)>("g_object_unref");
      makeCancellable=symbol<decltype(makeCancellable)>("g_cancellable_new");
      cancel=symbol<decltype(cancel)>("g_cancellable_cancel");
    }

    std::optional<bool> read(Cancellable* cancellation, const char* key) {
      constexpr int sessionBus=2; // G_BUS_TYPE_SESSION
      auto connection=std::unique_ptr<Connection,decltype(unrefObject)>(
        bus(sessionBus,cancellation,nullptr),unrefObject);
      if(!connection)return {};
      auto request=[&](const char* method) {
        // A bounded call on the worker, not the UI/render thread.
        return std::unique_ptr<Variant,decltype(unrefVariant)>(call(connection.get(),
          "org.freedesktop.portal.Desktop","/org/freedesktop/portal/desktop",
          "org.freedesktop.portal.Settings",method,
          makeVariant("(ss)","org.freedesktop.appearance",key),
          nullptr,0,350,cancellation,nullptr),unrefVariant);
      };
      auto reply=request("ReadOne");
      bool legacy=false;
      if(!reply){reply=request("Read");legacy=true;}
      return decode(reply.get(),legacy);
    }

    std::optional<bool> decode(Variant* reply,bool legacy) const {
      if(!reply||std::strcmp(type(reply),"(v)")!=0)return {};
      auto wrapper=std::unique_ptr<Variant,decltype(unrefVariant)>(
        child(reply,0),unrefVariant);
      if(!wrapper||std::strcmp(type(wrapper.get()),"v")!=0)return {};
      auto value=std::unique_ptr<Variant,decltype(unrefVariant)>(
        unwrap(wrapper.get()),unrefVariant);
      if(legacy&&value&&std::strcmp(type(value.get()),"v")==0)
        value.reset(unwrap(value.get()));
      if(!value||std::strcmp(type(value.get()),"u")!=0)return {};
      // Both reduced-motion and contrast: 0=no preference, 1=requested; other uint32 values
      // map to no preference per its spec. Missing/malformed replies
      // above are unknown and never fabricated as no preference.
      return uint32(value.get())==1;
    }
  };

}
