#pragma once
#include <ladybyte/ui/overlay_contract.h>
#include <ladybyte/ui/layout.h>
#include <algorithm>
#include <cmath>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace ladybyte::ui::detail {
  struct OverlayProjection {
    int placement=5, alignment{};
    float dx{},dy{},padding{};
    Rect fixed{};
    int anchor{};
    bool flip=true,shift=true,matchWidth{},matchHeight{},fit{},passThrough{},interactive=true,restore{};
    int priority{};
    bool modal{},outside{},escape{},forward{},focus{};
    std::vector<int> fallbacks;
  };
  inline OverlayProjection decodeOverlay(std::string_view value) {
    std::istringstream in{std::string(value)};
    in.imbue(std::locale::classic());
    OverlayProjection o;
    if(!(in>>o.placement>>o.alignment>>o.dx>>o.dy>>o.padding>>o.fixed.x>>o.fixed.y>>o.fixed.width>>o.fixed.height
      >>o.anchor>>o.flip>>o.shift>>o.matchWidth>>o.matchHeight>>o.fit>>o.passThrough>>o.interactive>>o.restore
      >>o.priority>>o.modal>>o.outside>>o.escape>>o.forward>>o.focus))throw std::invalid_argument("Invalid overlay projection");
    int p;while(in>>p)o.fallbacks.push_back(p);
    return o;
  }
  inline Rect overlayFrame(const OverlayProjection& o, Size viewport,Size natural,Rect a,bool rtl) {
    const auto pad=std::min({o.padding,viewport.width/2,viewport.height/2});
    const auto vw=std::max(0.f,viewport.width-2*pad),vh=std::max(0.f,viewport.height-2*pad);
    float w=std::clamp(o.matchWidth?a.width:natural.width,0.f,vw),h=std::clamp(o.matchHeight?a.height:natural.height,0.f,vh);
    auto available=[&](int side){switch(side){case 0:return viewport.height-pad-a.y-a.height-o.dy;case 1:return a.y-pad-o.dy;
      case 2:return a.x-pad-o.dy;case 3:return viewport.width-pad-a.x-a.width-o.dy;default:return unbounded;}};
    int side=o.placement;
    if(o.flip&&side<4&&available(side)<(side<2?h:w)){
      auto options=o.fallbacks.empty()?std::vector<int>{side^1}:o.fallbacks;
      for(auto p:options)if(p>=0&&p<=5&&available(p)>available(side)){side=p;if(available(p)>=(p<2?h:w))break;}
    }
    if(o.fit&&side<4){if(side<2)h=std::max(0.f,std::min(h,available(side)));else w=std::max(0.f,std::min(w,available(side)));}
    auto cross=[&](float start,float extent,float size,bool reverse){return start+(o.alignment==1?(extent-size)/2:((o.alignment==0)!=reverse)?0:extent-size);};
    float x=a.x+o.dx,y=a.y+o.dy;
    if(side<2){x=cross(a.x,a.width,w,rtl)+(rtl?-o.dx:o.dx);y=side==0?a.y+a.height+o.dy:a.y-h-o.dy;}
    else if(side<4){x=side==2?a.x-w-o.dy:a.x+a.width+o.dy;y=cross(a.y,a.height,h,false)+o.dx;}
    else if(side==4){x=(viewport.width-w)/2+o.dx;y=(viewport.height-h)/2+o.dy;}
    if(o.shift){x=std::clamp(x,pad,std::max(pad,viewport.width-pad-w));y=std::clamp(y,pad,std::max(pad,viewport.height-pad-h));}
    return {x,y,w,h};
  }
}
