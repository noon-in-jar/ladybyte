#pragma once
#include <ladybyte/graphics/canvas.h>
#include <iomanip>
#include <locale>
#include <sstream>
#include <unordered_map>
#include <type_traits>

// Serialize a retained display list once per invalidated frame, rather than
// crossing the C++/DOM boundary for every tile. Images are deduplicated within
// the frame. Only numeric commands and owned premultiplied pixels are sent.
namespace ladybyte::ui::web_detail {
  inline std::string canvasFrame(const graphics::DisplayList& list) {
    using namespace graphics;
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::setprecision(17);
    auto n = [&](double value) { if(!std::isfinite(value)) throw std::invalid_argument("Non-finite Canvas geometry"); out << value; };
    auto values = [&](auto... value) { ((out << ',', n(double(value))), ...); };
    auto color = [&](Color c) { out << '[' << int(c.red) << ',' << int(c.green) << ',' << int(c.blue) << ',' << int(c.alpha) << ']'; };
    auto rect = [&](auto r) { values(r.x,r.y,r.width,r.height); };
    auto paint = [&](const Paint& p) {
      out << ",["; color(p.color); values(p.opacity,int(p.composite),int(p.style),p.strokeWidth,int(p.cap),int(p.join),p.dashOffset);
      out << ",["; bool first=true; for(double d:p.dashes){if(!first)out<<',';first=false;n(d);} out<<"],";
      auto stops = [&](const auto& g) { out << ",["; bool first=true; for(auto s:g.stops){if(!first)out<<',';first=false;out<<'[';n(s.offset);out<<',';color(s.color);out<<']';}out<<']'; };
      if(auto* g=std::get_if<LinearGradient>(&p.gradient)){out<<"[1";values(g->start.x,g->start.y,g->end.x,g->end.y);stops(*g);out<<']';}
      else if(auto* g=std::get_if<RadialGradient>(&p.gradient)){out<<"[2";values(g->center.x,g->center.y,g->radius);stops(*g);out<<']';}
      else out<<"null";
      out << ']';
    };
    std::unordered_map<const ImageData*,std::size_t> ids;
    std::vector<ImageResource> images;
    for(const auto& c:list.commands()) if(auto* i=std::get_if<DrawImage>(&c);i && i->image)
      if(ids.emplace(i->image.get(),images.size()).second) images.push_back(i->image);
    out<<"[[";bool first=true;
    for(const auto& image:images){
      if(!first)out<<',';first=false;
      out<<'['<<image->size().width<<','<<image->size().height<<",\"";
      out<<std::hex<<std::setfill('0');for(auto pixel:image->pixels())out<<std::setw(8)<<pixel;
      out<<std::dec<<"\"]";
    }
    out<<"],[";
    first=true;int depth=0;
    for(const auto& command:list.commands()){
      if(!first)out<<',';first=false;
      std::visit([&](const auto& c){
        using T=std::decay_t<decltype(c)>;
        if constexpr(std::is_same_v<T,Save>){++depth;out<<"[0";}
        else if constexpr(std::is_same_v<T,Restore>){if(depth--<=0)throw std::invalid_argument("Unbalanced Canvas restore");out<<"[1";}
        else if constexpr(std::is_same_v<T,Translate>){out<<"[2";values(c.offset.x,c.offset.y);}
        else if constexpr(std::is_same_v<T,Transform>){out<<"[3";auto& m=c.matrix;values(m[0][0],m[0][1],m[1][0],m[1][1],m[2][0],m[2][1]);}
        else if constexpr(std::is_same_v<T,ClipRect>){out<<"[4";rect(c.rect);}
        else if constexpr(std::is_same_v<T,DrawRect>){out<<"[5";rect(c.rect);values(c.radius);paint(c.paint);}
        else if constexpr(std::is_same_v<T,DrawEllipse>){out<<"[6";rect(c.rect);paint(c.paint);}
        else if constexpr(std::is_same_v<T,DrawPath>){
          out<<"[7,[";bool first=true;for(auto seg:c.path.segments){if(!first)out<<',';first=false;out<<'['<<int(seg.verb);values(seg.end.x,seg.end.y,seg.first.x,seg.first.y,seg.second.x,seg.second.y);out<<']';}out<<']';paint(c.paint);
        }
        else if constexpr(std::is_same_v<T,DrawImage>){
          out<<"[8";values(ids.at(c.image.get()));rect(c.source);rect(c.destination);values(c.opacity,int(c.filter));}
        else if constexpr(std::is_same_v<T,DrawGlyphRun>) throw std::invalid_argument("Canvas shaped text playback requires the native SDL text engine");
        out<<']';
      },command);
    }
    if(depth)throw std::invalid_argument("Unbalanced Canvas save");
    out<<"]]";
    return out.str();
  }
}
