#pragma once

// Optional, read-only XInput2 evidence. Use the existing SDL X11 connection
// and checked XCB replies; never register input, change XI versions, alter
// Xlib's global error handler, or inspect a /dev/input node.
#include <SDL3/SDL.h>
#include <dlfcn.h>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

namespace ladybyte::application::detail::x11 {
  using Bytes=std::span<const std::byte>;
  using Atom=std::uint32_t;
  using Device=std::uint16_t;
  // XCB reply packets are in native client byte order. Decode the documented
  // XI2 wire fields, with bounds checks, rather than requiring libXi or XCB
  // development headers in a headless SDK build. The generated system XCB
  // headers are used separately to verify these offsets and cookie ABI.
  template<class T> T field(Bytes bytes,std::size_t offset) {
    T value{};
    if(offset<=bytes.size() && sizeof(T)<=bytes.size()-offset)
      std::memcpy(&value,bytes.data()+offset,sizeof(T));
    return value;
  }
  inline bool replySizeValid(Bytes bytes) {
    return bytes.size()>=32 && field<std::uint8_t>(bytes,0)==1 &&
      std::uint64_t{field<std::uint32_t>(bytes,4)}*4==bytes.size()-32;
  }

  struct AxisAtoms { Atom x{},y{}; };
  inline std::vector<Device> cursorCandidates(Bytes bytes,AxisAtoms axes) {
    std::vector<Device> result;
    if(!replySizeValid(bytes)||!axes.x||!axes.y||axes.x==axes.y)return result;
    const auto count=field<std::uint16_t>(bytes,8);
    std::size_t offset=32;
    for(unsigned i=0;i<count;++i) {
      // xcb_input_xi_device_info_t, then the padded device name and classes.
      if(offset>bytes.size()||bytes.size()-offset<12)return {};
      const auto id=field<Device>(bytes,offset);
      const auto type=field<std::uint16_t>(bytes,offset+2);
      const auto attachment=field<Device>(bytes,offset+4);
      const auto classes=field<std::uint16_t>(bytes,offset+6);
      const auto nameLength=field<std::uint16_t>(bytes,offset+8);
      const bool enabled=field<std::uint8_t>(bytes,offset+10)!=0;
      const auto namePadded=(std::size_t{nameLength}+3)&~std::size_t{3};
      offset+=12;
      if(namePadded>bytes.size()-offset)return {};
      offset+=namePadded;
      bool x=false,y=false,buttons=false,directTouch=false;
      for(unsigned j=0;j<classes;++j) {
        if(offset>bytes.size()||bytes.size()-offset<8)return {};
        const auto kind=field<std::uint16_t>(bytes,offset);
        const auto size=std::size_t{field<std::uint16_t>(bytes,offset+2)}*4;
        const auto source=field<Device>(bytes,offset+4);
        if(size<8||size>bytes.size()-offset)return {};
        if(source==id) {
          if(kind==1) { // XIButtonClass
            const auto num=std::size_t{field<std::uint16_t>(bytes,offset+6)};
            // Button label atoms and the padded button-state bitmask.
            if(size<8+num*4+((num+31)/32)*4)return {};
            buttons|=num>0;
          } else if(kind==2) { // XIValuatorClass
            if(size<44)return {};
            const auto label=field<Atom>(bytes,offset+8);
            const auto mode=field<std::uint8_t>(bytes,offset+40);
            if(mode==0) { // XIModeRelative
              x|=label==axes.x;
              y|=label==axes.y;
            }
          } else if(kind==8) { // XITouchClass
            directTouch|=field<std::uint8_t>(bytes,offset+6)==1;
          }
        }
        offset+=size;
      }
      // XISlavePointer only: master/core and floating pointers do not prove
      // an active attached cursor. Direct touch must not masquerade as one.
      if(id>1 && type==3 && attachment && enabled && x&&y&&buttons&&!directTouch)
        result.push_back(id);
    }
    if(offset!=bytes.size())return {};
    return result;
  }

  inline bool hasProperty(Bytes bytes,Atom property) {
    if(!property||!replySizeValid(bytes))return false;
    const auto count=field<std::uint16_t>(bytes,8);
    if(std::size_t{count}*4!=bytes.size()-32)return false;
    for(unsigned i=0;i<count;++i)
      if(field<Atom>(bytes,32+std::size_t{i}*4)==property)return true;
    return false;
  }

  inline bool localDisplay(std::string_view name) {
    // Limit synchronous requests to a local X server, not a forwarded or
    // remote TCP display. The name is from SDL's actual Display connection.
    if(name.starts_with("unix/"))name.remove_prefix(5);
    else if(name.starts_with("unix:"))name.remove_prefix(4);
    if(!name.starts_with(':'))return false;
    name.remove_prefix(1);
    return !name.empty()&&name.front()>='0'&&name.front()<='9';
  }

  struct Display;
  struct Connection;
  struct Error;
  struct Cookie { unsigned int sequence; };
  struct AtomReply;
  struct DeviceReply;
  struct PropertyReply;
  struct Api {
    struct CloseLibrary { void operator()(void* lib) const { if(lib)dlclose(lib); } };
    using Library=std::unique_ptr<void,CloseLibrary>;
    using Reply=std::unique_ptr<void,decltype(&std::free)>;
    Library xlib{dlopen("libX11.so.6",RTLD_LAZY|RTLD_LOCAL)};
    Library xlibXcb{dlopen("libX11-xcb.so.1",RTLD_LAZY|RTLD_LOCAL)};
    Library xcb{dlopen("libxcb.so.1",RTLD_LAZY|RTLD_LOCAL)};
    Library input{dlopen("libxcb-xinput.so.0",RTLD_LAZY|RTLD_LOCAL)};
    template<class T> static T symbol(const Library& lib,const char* name) {
      return lib?reinterpret_cast<T>(dlsym(lib.get(),name)):nullptr;
    }
    char* (*displayString)(Display*)=symbol<decltype(displayString)>(xlib,"XDisplayString");
    Connection* (*connection)(Display*)=symbol<decltype(connection)>(xlibXcb,"XGetXCBConnection");
    int (*connectionError)(Connection*)=symbol<decltype(connectionError)>(xcb,"xcb_connection_has_error");
    Cookie (*intern)(Connection*,std::uint8_t,std::uint16_t,const char*)=
      symbol<decltype(intern)>(xcb,"xcb_intern_atom");
    AtomReply* (*internReply)(Connection*,Cookie,Error**)=
      symbol<decltype(internReply)>(xcb,"xcb_intern_atom_reply");
    Cookie (*query)(Connection*,Device)=symbol<decltype(query)>(input,"xcb_input_xi_query_device");
    DeviceReply* (*queryReply)(Connection*,Cookie,Error**)=
      symbol<decltype(queryReply)>(input,"xcb_input_xi_query_device_reply");
    Cookie (*properties)(Connection*,Device)=symbol<decltype(properties)>(input,"xcb_input_xi_list_properties");
    PropertyReply* (*propertiesReply)(Connection*,Cookie,Error**)=
      symbol<decltype(propertiesReply)>(input,"xcb_input_xi_list_properties_reply");

    bool available() const {
      return displayString&&connection&&connectionError&&intern&&internReply&&
        query&&queryReply&&properties&&propertiesReply;
    }

    template<class Reader> static Reply reply(Connection* c,Cookie cookie,Reader read) {
      Error* error=nullptr;
      Reply result(read(c,cookie,&error),std::free);
      Reply releaseError(error,std::free);
      if(error)result.reset();
      return result;
    }
    static Bytes bytes(const Reply& reply) {
      if(!reply)return {};
      const auto* data=static_cast<const std::byte*>(reply.get());
      // The XCB reply allocator provides 32 bytes plus the advertised
      // payload. Bound the amount of data interpreted by our parser.
      const Bytes head{data,32};
      const auto size=std::uint64_t{field<std::uint32_t>(head,4)}*4;
      if(size>4*1024*1024)return {};
      return {data,32+static_cast<std::size_t>(size)};
    }

    bool cursor(Display* display) const {
      if(!available()||!display)return false;
      const auto* name=displayString(display);
      if(!name||!localDisplay(name))return false;
      auto* conn=connection(display);
      if(!conn||connectionError(conn))return false;
      // SDL has negotiated XI2 already (the caller checks its registered
      // device inventory). Pipeline read-only requests without changing the
      // connection's XI version or Xlib/XCB event queue ownership.
      const auto q=query(conn,0); // XIAllDevices
      const auto xc=intern(conn,1,5,"Rel X");
      const auto yc=intern(conn,1,5,"Rel Y");
      const auto nc=intern(conn,1,11,"Device Node");
      auto xr=reply(conn,xc,internReply);
      auto yr=reply(conn,yc,internReply);
      auto nr=reply(conn,nc,internReply);
      auto qr=reply(conn,q,queryReply);
      const auto node=field<Atom>(bytes(nr),8);
      if(!node)return false;
      const auto candidates=cursorCandidates(bytes(qr),
        {field<Atom>(bytes(xr),8),field<Atom>(bytes(yr),8)});
      for(const auto id:candidates) {
        // The Xorg input-driver Device Node property distinguishes a backed
        // slave device from the server's synthetic master/XTEST pointer.
        // Query property *names*, never its value or the device node itself.
        // Checked XCB replies consume hot-unplug BadDevice errors safely.
        const auto prop=reply(conn,properties(conn,id),propertiesReply);
        if(hasProperty(bytes(prop),node))return true;
      }
      return false;
    }
  };

  inline bool cursorAvailable() noexcept {
    try {
      // SDL X11 falls back to one nameless default virtual mouse when XI2
      // is absent. Only use XI2 if its named mouse inventory was registered.
      int count=0;
      std::unique_ptr<SDL_MouseID,decltype(&SDL_free)> mice(SDL_GetMice(&count),SDL_free);
      bool negotiated=false;
      if(mice)for(int i=0;i<count;++i) {
        const auto id=mice.get()[i];
        if(!id||id==SDL_TOUCH_MOUSEID||id==SDL_PEN_MOUSEID)continue;
        const auto* name=SDL_GetMouseNameForID(id);
        if(name&&*name){negotiated=true;break;}
      }
      if(!negotiated)return false;
      std::unique_ptr<SDL_Window*,decltype(&SDL_free)> windows(SDL_GetWindows(&count),SDL_free);
      if(!windows)return false;
      static const Api api;
      if(!api.available())return false;
      for(int i=0;i<count;++i) {
        auto props=SDL_GetWindowProperties(windows.get()[i]);
        auto* display=static_cast<Display*>(SDL_GetPointerProperty(
          props,SDL_PROP_WINDOW_X11_DISPLAY_POINTER,nullptr));
        if(display)return api.cursor(display);
      }
    } catch(...) {} // optional runtime or allocation failure is unknown
    return false;
  }
}
