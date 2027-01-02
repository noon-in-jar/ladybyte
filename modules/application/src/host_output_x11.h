#pragma once

// Optional read-only RandR evidence, acquired on SDL's own local connection.
// No Xlib error handler, event selection, screen reconfiguration or link-time
// RandR dependency. Wire offsets follow X11/randrproto.h and xcb/randr.h.
#include "host_media_x11.h"
#include <ladybyte/css/media.h>
#include <algorithm>
#include <array>
#include <optional>

namespace ladybyte::application::detail::x11::scan {
  using Id=std::uint32_t;
  using Stamp=std::uint32_t;
  struct Rect {
    int x{},y{},w{},h{};
    bool operator==(const Rect&) const = default;
    bool valid() const {return w>0&&h>0;}
    bool intersects(Rect b) const {
      return valid()&&b.valid()&&std::int64_t(x)<std::int64_t(b.x)+b.w&&
        std::int64_t(b.x)<std::int64_t(x)+w&&std::int64_t(y)<std::int64_t(b.y)+b.h&&
        std::int64_t(b.y)<std::int64_t(y)+h;
    }
    bool contains(Rect b) const {
      return valid()&&b.valid()&&b.x>=x&&b.y>=y&&
        std::int64_t(b.x)+b.w<=std::int64_t(x)+w&&std::int64_t(b.y)+b.h<=std::int64_t(y)+h;
    }
  };
  inline std::size_t padded(std::size_t n) {return (n+3)&~std::size_t{3};}
  inline bool uniqueIds(const std::vector<Id>& ids) {
    for(std::size_t i=0;i<ids.size();++i)
      if(!ids[i]||std::find(ids.begin(),ids.begin()+i,ids[i])!=ids.begin()+i)return false;
    return true;
  }
  inline std::vector<Id> idsAt(Bytes b,std::size_t at,std::size_t count) {
    std::vector<Id> result;
    if(at>b.size()||count>(b.size()-at)/4)return result;
    result.reserve(count);
    for(std::size_t i=0;i<count;++i)result.push_back(field<Id>(b,at+i*4));
    return result;
  }
  struct Mode {
    Id id{};
    std::uint16_t width{},height{};
    std::uint32_t clock{},flags{};
    std::array<std::uint16_t,7> timing{}; // sync starts/ends, totals, skew
    bool operator==(const Mode&) const = default;
    bool validTiming() const {
      return id&&width&&height&&clock&&timing[2]>=width&&timing[6]>=height&&
        timing[0]>=width&&timing[1]>=timing[0]&&timing[2]>=timing[1]&&
        timing[4]>=height&&timing[5]>=timing[4]&&timing[6]>=timing[5];
    }
  };
  struct Resources {
    Stamp time{},config{};
    std::vector<Id> crtcs,outputs;
    std::vector<Mode> modes;
    bool operator==(const Resources&) const = default;
  };
  inline std::optional<Resources> resources(Bytes b) {
    if(!replySizeValid(b))return {};
    const auto nc=field<std::uint16_t>(b,16),no=field<std::uint16_t>(b,18),
      nm=field<std::uint16_t>(b,20),nn=field<std::uint16_t>(b,22);
    // Bound synchronous requests even for an unusual/virtual server.
    if(!nc||!no||!nm||nc>128||no>128||nm>4096)return {};
    const std::size_t modeStart=32+4*(std::size_t(nc)+no),nameStart=modeStart+32*std::size_t(nm);
    if(b.size()!=nameStart+padded(nn))return {};
    Resources r{field<Stamp>(b,8),field<Stamp>(b,12),idsAt(b,32,nc),idsAt(b,32+4*nc,no),{}};
    if(!uniqueIds(r.crtcs)||!uniqueIds(r.outputs))return {};
    std::size_t nameBytes=0;
    std::vector<Id> modeIds;
    for(std::size_t i=0;i<nm;++i) {
      const auto o=modeStart+32*i;
      Mode m{field<Id>(b,o),field<std::uint16_t>(b,o+4),field<std::uint16_t>(b,o+6),
        field<std::uint32_t>(b,o+8),field<std::uint32_t>(b,o+28),{}};
      for(std::size_t j=0;j<m.timing.size();++j)m.timing[j]=field<std::uint16_t>(b,o+12+2*j);
      nameBytes+=field<std::uint16_t>(b,o+26);
      modeIds.push_back(m.id);r.modes.push_back(m);
    }
    if(nameBytes!=nn||!uniqueIds(modeIds))return {};
    return r;
  }
  struct Crtc {
    Id id{},mode{};Stamp time{};Rect bounds;
    std::uint16_t rotation{};
    std::vector<Id> outputs;
    bool operator==(const Crtc&) const = default;
  };
  inline std::optional<Crtc> crtc(Bytes b,Id id) {
    if(!replySizeValid(b)||!id||field<std::uint8_t>(b,1)!=0)return {};
    const auto n=field<std::uint16_t>(b,28),p=field<std::uint16_t>(b,30);
    if(b.size()!=32+4*(std::size_t(n)+p)||n>128||p>128)return {};
    Crtc r{id,field<Id>(b,20),field<Stamp>(b,8),
      {field<std::int16_t>(b,12),field<std::int16_t>(b,14),field<std::uint16_t>(b,16),field<std::uint16_t>(b,18)},
      field<std::uint16_t>(b,24),idsAt(b,32,n)};
    if(!uniqueIds(r.outputs))return {};
    // Disabled CRTCs are legitimate but must not own active outputs.
    if(!r.mode) {if(n||r.bounds.w||r.bounds.h)return {};}
    else if(!r.bounds.valid()||!n)return {};
    return r;
  }
  // Transformed or panning desktops may not have a fixed one-to-one
  // window/CRTC mapping. Accept only a steady untransformed configuration.
  inline bool fixedTransform(Bytes b) {
    if(!replySizeValid(b)||b.size()<96)return false;
    const auto pn=field<std::uint16_t>(b,88),pf=field<std::uint16_t>(b,90),
      cn=field<std::uint16_t>(b,92),cf=field<std::uint16_t>(b,94);
    if(b.size()!=96+padded(pn)+4*std::size_t(pf)+padded(cn)+4*std::size_t(cf))return false;
    for(std::size_t i=0;i<9;++i) {
      const auto expected=i%4==0?65536:0;
      if(field<std::int32_t>(b,8+4*i)!=expected||field<std::int32_t>(b,48+4*i)!=expected)return false;
    }
    return true;
  }
  inline std::optional<Stamp> fixedPanning(Bytes b,Rect bounds) {
    if(!replySizeValid(b)||b.size()!=36||field<std::uint8_t>(b,1)!=0)return {};
    const auto x=field<std::uint16_t>(b,12),y=field<std::uint16_t>(b,14),
      w=field<std::uint16_t>(b,16),h=field<std::uint16_t>(b,18);
    if((w&&(w!=bounds.w||x!=bounds.x))||(h&&(h!=bounds.h||y!=bounds.y)))return {};
    return field<Stamp>(b,8);
  }
  struct Output {
    Id id{},crtc{};Stamp time{};
    std::vector<Id> modes;
    bool operator==(const Output&) const = default;
  };
  inline std::optional<Output> output(Bytes b,Id id) {
    if(!replySizeValid(b)||b.size()<36||!id||field<std::uint8_t>(b,1)!=0||
       field<std::uint8_t>(b,24)!=0)return {}; // RR_Connected only
    const auto nc=field<std::uint16_t>(b,26),nm=field<std::uint16_t>(b,28),
      np=field<std::uint16_t>(b,30),ncl=field<std::uint16_t>(b,32),nn=field<std::uint16_t>(b,34);
    if(!nc||!nm||np>nm||!nn||b.size()!=36+4*(std::size_t(nc)+nm+ncl)+padded(nn))return {};
    Output r{id,field<Id>(b,12),field<Stamp>(b,8),idsAt(b,36+4*nc,nm)};
    const auto possible=idsAt(b,36,nc);
    if(!r.crtc||!uniqueIds(possible)||!uniqueIds(r.modes)||
       std::find(possible.begin(),possible.end(),r.crtc)==possible.end())return {};
    return r;
  }
  // A connected virtual output can advertise fabricated timings. Require
  // a complete, checksummed EDID property as connector evidence, not as a
  // scan source. No vendor/serial is persisted, logged or used to infer scan.
  inline std::optional<std::vector<std::byte>> edid(Bytes b) {
    if(!replySizeValid(b)||field<std::uint8_t>(b,1)!=8||field<Id>(b,8)!=19||field<Id>(b,12))return {};
    const auto n=field<std::uint32_t>(b,16);
    if(n<128||n>32768||n%128||b.size()!=32+n)return {};
    const auto data=b.subspan(32,n);
    constexpr std::array<std::uint8_t,8> header{0,255,255,255,255,255,255,0};
    for(std::size_t i=0;i<header.size();++i)if(field<std::uint8_t>(data,i)!=header[i])return {};
    if((std::size_t(field<std::uint8_t>(data,126))+1)*128!=n)return {};
    for(std::size_t start=0;start<n;start+=128) {
      unsigned sum=0;for(std::size_t i=0;i<128;++i)sum+=field<std::uint8_t>(data,start+i);
      if(sum%256)return {};
    }
    return std::vector<std::byte>(data.begin(),data.end());
  }
  struct Window {Id root{};Rect bounds;bool operator==(const Window&) const = default;};
  inline std::optional<Window> window(Bytes geometry,Bytes translated,Bytes attrs) {
    if(!replySizeValid(geometry)||geometry.size()!=32||!replySizeValid(translated)||translated.size()!=32||
       !replySizeValid(attrs)||attrs.size()!=44||field<std::uint8_t>(attrs,26)!=2||
       field<std::uint16_t>(attrs,12)!=1||field<std::uint8_t>(translated,1)!=1)return {};
    Window w{field<Id>(geometry,8),{field<std::int16_t>(translated,12),field<std::int16_t>(translated,14),
      field<std::uint16_t>(geometry,16),field<std::uint16_t>(geometry,18)}};
    if(!w.root||!w.bounds.valid())return {};
    return w;
  }
  struct Candidate {Id crtc{},output{};Mode mode;bool operator==(const Candidate&) const = default;};
  inline std::optional<Candidate> candidate(const Resources& r,const std::vector<Crtc>& crtcs,
      Rect display,Window w) {
    if(!w.root||!display.contains(w.bounds)||crtcs.size()!=r.crtcs.size())return {};
    std::optional<Candidate> selected;
    std::vector<Id> usedOutputs;
    for(std::size_t i=0;i<crtcs.size();++i) {
      const auto& c=crtcs[i];if(c.id!=r.crtcs[i])return {};
      if(!c.mode)continue;
      for(auto id:c.outputs) {
        if(std::find(usedOutputs.begin(),usedOutputs.end(),id)!=usedOutputs.end()||
           std::find(r.outputs.begin(),r.outputs.end(),id)==r.outputs.end())return {};
        usedOutputs.push_back(id);
      }
      if(!c.bounds.intersects(display))continue;
      // No overlapping/clone/split desktop, ambiguous or spanning window.
      if(selected||c.bounds!=display||c.outputs.size()!=1||
         std::find(r.outputs.begin(),r.outputs.end(),c.outputs.front())==r.outputs.end())return {};
      const auto mode=std::find_if(r.modes.begin(),r.modes.end(),[&](const Mode& m){return m.id==c.mode;});
      if(mode==r.modes.end()||!mode->validTiming())return {};
      const auto rot=c.rotation&15;
      if((c.rotation&~63u)||(rot!=1&&rot!=2&&rot!=4&&rot!=8))return {};
      const bool swapped=rot==2||rot==8;
      if(c.bounds.w!=(swapped?mode->height:mode->width)||c.bounds.h!=(swapped?mode->width:mode->height))return {};
      selected=Candidate{c.id,c.outputs.front(),*mode};
    }
    return selected;
  }
  struct Snapshot {
    Window window;Rect screen;Resources resources;std::vector<Crtc> crtcs;
    Candidate selected;Output output;std::vector<std::byte> edid;std::vector<Stamp> panning;
    bool operator==(const Snapshot&) const = default;
  };
  inline std::optional<css::MediaScan> stableScan(const std::optional<Snapshot>& a,const std::optional<Snapshot>& b) {
    if(!a||!b||*a!=*b)return {};
    const auto selected=candidate(a->resources,a->crtcs,a->screen,a->window);
    if(!selected||*selected!=a->selected||a->output.id!=selected->output||
       a->output.crtc!=selected->crtc||a->edid.empty()||
       std::find(a->output.modes.begin(),a->output.modes.end(),selected->mode.id)==a->output.modes.end()||
       a->panning.size()!=std::count_if(a->crtcs.begin(),a->crtcs.end(),[](const Crtc& c){return c.mode!=0;}))return {};
    return (selected->mode.flags&0x10u)?css::MediaScan::Interlace:css::MediaScan::Progressive;
  }
  struct GeometryReply;struct TranslationReply;struct AttributesReply;struct ExtensionReply;
  struct ResourcesReply;struct CrtcReply;struct OutputReply;struct PropertyReply;struct TransformReply;struct PanningReply;
  struct ScanApi {
    Api base;
    Api::Library randr{dlopen("libxcb-randr.so.0",RTLD_LAZY|RTLD_LOCAL)};
    Cookie (*extension)(Connection*,std::uint16_t,const char*)=Api::symbol<decltype(extension)>(base.xcb,"xcb_query_extension");
    ExtensionReply* (*extensionReply)(Connection*,Cookie,Error**)=Api::symbol<decltype(extensionReply)>(base.xcb,"xcb_query_extension_reply");
    Cookie (*geometry)(Connection*,Id)=Api::symbol<decltype(geometry)>(base.xcb,"xcb_get_geometry");
    GeometryReply* (*geometryReply)(Connection*,Cookie,Error**)=Api::symbol<decltype(geometryReply)>(base.xcb,"xcb_get_geometry_reply");
    Cookie (*translate)(Connection*,Id,Id,std::int16_t,std::int16_t)=Api::symbol<decltype(translate)>(base.xcb,"xcb_translate_coordinates");
    TranslationReply* (*translateReply)(Connection*,Cookie,Error**)=Api::symbol<decltype(translateReply)>(base.xcb,"xcb_translate_coordinates_reply");
    Cookie (*attrs)(Connection*,Id)=Api::symbol<decltype(attrs)>(base.xcb,"xcb_get_window_attributes");
    AttributesReply* (*attrsReply)(Connection*,Cookie,Error**)=Api::symbol<decltype(attrsReply)>(base.xcb,"xcb_get_window_attributes_reply");
    Cookie (*screen)(Connection*,Id)=Api::symbol<decltype(screen)>(randr,"xcb_randr_get_screen_resources_current");
    ResourcesReply* (*screenReply)(Connection*,Cookie,Error**)=Api::symbol<decltype(screenReply)>(randr,"xcb_randr_get_screen_resources_current_reply");
    Cookie (*crtcInfo)(Connection*,Id,Stamp)=Api::symbol<decltype(crtcInfo)>(randr,"xcb_randr_get_crtc_info");
    CrtcReply* (*crtcReply)(Connection*,Cookie,Error**)=Api::symbol<decltype(crtcReply)>(randr,"xcb_randr_get_crtc_info_reply");
    Cookie (*transform)(Connection*,Id)=Api::symbol<decltype(transform)>(randr,"xcb_randr_get_crtc_transform");
    TransformReply* (*transformReply)(Connection*,Cookie,Error**)=Api::symbol<decltype(transformReply)>(randr,"xcb_randr_get_crtc_transform_reply");
    Cookie (*panning)(Connection*,Id)=Api::symbol<decltype(panning)>(randr,"xcb_randr_get_panning");
    PanningReply* (*panningReply)(Connection*,Cookie,Error**)=Api::symbol<decltype(panningReply)>(randr,"xcb_randr_get_panning_reply");
    Cookie (*outputInfo)(Connection*,Id,Stamp)=Api::symbol<decltype(outputInfo)>(randr,"xcb_randr_get_output_info");
    OutputReply* (*outputReply)(Connection*,Cookie,Error**)=Api::symbol<decltype(outputReply)>(randr,"xcb_randr_get_output_info_reply");
    Cookie (*property)(Connection*,Id,Id,Id,std::uint32_t,std::uint32_t,std::uint8_t,std::uint8_t)=
      Api::symbol<decltype(property)>(randr,"xcb_randr_get_output_property");
    PropertyReply* (*propertyReply)(Connection*,Cookie,Error**)=Api::symbol<decltype(propertyReply)>(randr,"xcb_randr_get_output_property_reply");
    bool available() const {
      return base.displayString&&base.connection&&base.connectionError&&base.intern&&base.internReply&&
        extension&&extensionReply&&geometry&&geometryReply&&translate&&translateReply&&attrs&&attrsReply&&screen&&screenReply&&
        crtcInfo&&crtcReply&&transform&&transformReply&&panning&&panningReply&&outputInfo&&outputReply&&property&&propertyReply;
    }
    std::optional<Snapshot> snapshot(Display* display,Id xid,Rect bounds) const {
      if(!available()||!display||!xid||!bounds.valid())return {};
      const auto* name=base.displayString(display);
      if(!name||!localDisplay(name))return {};
      auto* c=base.connection(display);if(!c||base.connectionError(c))return {};
      // Do not submit extension requests to a server without RandR: XCB
      // may mark the shared connection fatal for unsupported extensions.
      auto ext=Api::reply(c,extension(c,5,"RANDR"),extensionReply);
      const auto extBytes=Api::bytes(ext);
      if(!replySizeValid(extBytes)||extBytes.size()!=32||field<std::uint8_t>(extBytes,8)!=1||
         field<std::uint8_t>(extBytes,9)<128)return {};
      auto geom=Api::reply(c,geometry(c,xid),geometryReply);
      const auto root=field<Id>(Api::bytes(geom),8);if(!root)return {};
      auto tr=Api::reply(c,translate(c,xid,root,0,0),translateReply);
      auto at=Api::reply(c,attrs(c,xid),attrsReply);
      auto w=window(Api::bytes(geom),Api::bytes(tr),Api::bytes(at));
      if(!w||!bounds.contains(w->bounds))return {};
      auto sr=Api::reply(c,screen(c,root),screenReply);
      auto r=resources(Api::bytes(sr));if(!r)return {};
      std::vector<Crtc> cs;std::vector<Stamp> panningStamps;
      for(auto id:r->crtcs) {
        auto resp=Api::reply(c,crtcInfo(c,id,r->config),crtcReply);
        auto info=crtc(Api::bytes(resp),id);if(!info)return {};
        if(info->mode) {
          auto tr=Api::reply(c,transform(c,id),transformReply);
          if(!fixedTransform(Api::bytes(tr)))return {};
          auto pr=Api::reply(c,panning(c,id),panningReply);
          auto stamp=fixedPanning(Api::bytes(pr),info->bounds);if(!stamp)return {};
          panningStamps.push_back(*stamp);
        }
        cs.push_back(std::move(*info));
      }
      auto selected=candidate(*r,cs,bounds,*w);if(!selected)return {};
      auto id=selected->output;
      auto op=Api::reply(c,outputInfo(c,id,r->config),outputReply);
      auto o=output(Api::bytes(op),id);
      if(!o||o->crtc!=selected->crtc||std::find(o->modes.begin(),o->modes.end(),selected->mode.id)==o->modes.end())return {};
      auto atom=Api::reply(c,base.intern(c,1,4,"EDID"),base.internReply);
      auto edidAtom=field<Id>(Api::bytes(atom),8);if(!edidAtom)return {};
      auto prop=Api::reply(c,property(c,id,edidAtom,19,0,8192,0,0),propertyReply);
      auto evidence=edid(Api::bytes(prop));if(!evidence||base.connectionError(c))return {};
      return Snapshot{*w,bounds,std::move(*r),std::move(cs),*selected,std::move(*o),std::move(*evidence),std::move(panningStamps)};
    }
  };
  inline std::optional<css::MediaScan> current(SDL_Window* window,SDL_DisplayID expected) noexcept {
    try {
      const auto* driver=SDL_GetCurrentVideoDriver();
      if(!window||!expected||!driver||std::string_view(driver)!="x11")return {};
      struct Association {Display* connection{};Id xid{};Rect rect;bool operator==(const Association&) const = default;};
      auto association=[&]()->std::optional<Association> {
        if(SDL_GetWindowFlags(window)&(SDL_WINDOW_HIDDEN|SDL_WINDOW_MINIMIZED|SDL_WINDOW_EXTERNAL|
                                      SDL_WINDOW_TOOLTIP|SDL_WINDOW_POPUP_MENU))return {};
        if(SDL_GetDisplayForWindow(window)!=expected)return {};
        const auto props=SDL_GetWindowProperties(window);
        auto* connection=static_cast<Display*>(SDL_GetPointerProperty(props,SDL_PROP_WINDOW_X11_DISPLAY_POINTER,nullptr));
        const auto xid=SDL_GetNumberProperty(props,SDL_PROP_WINDOW_X11_WINDOW_NUMBER,0);
        SDL_Rect r{};if(!connection||xid<=0||xid>UINT32_MAX||!SDL_GetDisplayBounds(expected,&r))return {};
        return Association{connection,static_cast<Id>(xid),{r.x,r.y,r.w,r.h}};
      };
      const auto first=association();if(!first)return {};
      static const ScanApi api;
      const auto a=api.snapshot(first->connection,first->xid,first->rect);if(!a||association()!=first)return {};
      const auto b=api.snapshot(first->connection,first->xid,first->rect);
      if(association()!=first)return {};
      return stableScan(a,b);
    } catch(...) {return {};}
  }
}
