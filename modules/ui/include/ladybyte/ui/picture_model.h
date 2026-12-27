#pragma once
#include <ladybyte/ui/image_model.h>
#include <ladybyte/ui/viewport.h>
#include <algorithm>
#include <locale>
#include <sstream>
#include <cmath>
#include <optional>
#include <vector>
#include <unordered_set>

namespace ladybyte::ui {
  namespace detail {
    inline std::string_view pictureTrim(std::string_view s) {
      auto a=s.find_first_not_of(" \t\r\n\f");
      return a==s.npos ? std::string_view{} : s.substr(a,s.find_last_not_of(" \t\r\n\f")-a+1);
    }
    inline double pictureNumber(std::string_view s,bool allowZero=false) {
      // Floating-point from_chars requires iOS 16.3 on Apple libc++; the
      // classic locale stream preserves the existing iOS 15 deployment floor.
      if(s.empty() || s.starts_with('+'))throw std::invalid_argument("Expected picture descriptor");
      std::istringstream input{std::string(s)};
      input.imbue(std::locale::classic());
      double value{};
      input >> std::noskipws >> value;
      if(input.fail() || !input.eof() || !std::isfinite(value) || value<0 || (!allowZero && value==0))
        throw std::invalid_argument("Expected a finite picture descriptor");
      if(value==0 && s.substr(0,s.find_first_of("eE")).find_first_of("123456789")!=s.npos)
        throw std::invalid_argument("Picture descriptor underflow");
      return value;
    }
  }

  /// A nonvisual responsive-image alternative, ordered as in HTML picture.
  /// Only canonical exported bundle URIs can be referenced.
  class Source {
    public:
      struct Candidate {
        std::string uri;
        double amount=1;
        bool operator==(const Candidate&) const = default;
      };
      Source() = default;
      explicit Source(std::string value) { setSrcset(std::move(value)); }
      Source&& srcset(std::string value) && { setSrcset(std::move(value)); return std::move(*this); }
      Source&& source(std::string value) && { return std::move(*this).srcset(std::move(value)); }
      Source&& media(std::string value) && { setMedia(value); return std::move(*this); }
      Source&& sizes(std::string value) && {
        auto s=detail::pictureTrim(value);
        if(s=="100vw") slot_.reset();
        else {
          if(!s.ends_with("px")) throw std::invalid_argument("Picture sizes supports 100vw or fixed px");
          slot_=detail::pictureNumber(s.substr(0,s.size()-2));
        }
        return std::move(*this);
      }
      Source&& type(std::string value) && {
        for(auto& c:value)if(c>='A'&&c<='Z')c=char(c-'A'+'a');
        if(!value.empty() && (!value.starts_with("image/") || value.size()<=6 ||
          value.substr(6).find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789.+-")!=std::string::npos))
          throw std::invalid_argument("Expected an image MIME type");
        mime_=std::move(value); return std::move(*this);
      }
      bool operator==(const Source&) const = default;
      bool empty() const { return candidates_.empty(); }
      std::size_t count() const { return candidates_.size(); }
      bool matches(const ViewportMetrics& v) const {
        for(const auto& term: conditions_) {
          if (term.feature==Feature::Portrait) {
            if (!(v.size.height >= v.size.width && v.size.height>0)) return false;
          } else if(term.feature==Feature::Landscape) {
            if (!(v.size.width > v.size.height && v.size.height>0)) return false;
          } else {
            const bool width=term.feature==Feature::MinWidth||term.feature==Feature::MaxWidth;
            const auto actual=width?v.size.width:v.size.height;
            if(actual<=0) return false;
            const bool min=term.feature==Feature::MinWidth||term.feature==Feature::MinHeight;
            if(min ? actual<term.value : actual>term.value) return false;
          }
        }
        return true;
      }
      std::vector<std::string> ordered(const ViewportMetrics& v) const {
        auto candidates=candidates_;
        const double target=widths_?std::max(1.,slot_.value_or(v.size.width))*v.pixelRatio:v.pixelRatio;
        // Smallest adequate candidate, otherwise largest available. Preserve source order
        // for resources with no match or decode failure; no global downloads or I/O here.
        std::ranges::sort(candidates,[target](const auto& a,const auto& b) {
          const bool aa=a.amount>=target,bb=b.amount>=target;
          if(aa!=bb)return aa;
          return aa?a.amount<b.amount:a.amount>b.amount;
        });
        std::vector<std::string> result;
        for(auto& c:candidates)if(matchesType(c.uri))result.push_back(std::move(c.uri));
        return result;
      }

    private:
      enum class Feature { MinWidth,MaxWidth,MinHeight,MaxHeight,Portrait,Landscape };
      struct Condition { Feature feature; double value{}; bool operator==(const Condition&) const=default; };
      bool matchesType(std::string_view uri) const {
        if(mime_.empty())return true;
        const auto dot=uri.rfind('.');
        if(dot==uri.npos)return false;
        std::string extension(uri.substr(dot+1));
        for(auto& c:extension)if(c>='A'&&c<='Z')c=char(c-'A'+'a');
        if(mime_=="image/jpeg")return extension=="jpg"||extension=="jpeg";
        if(mime_=="image/svg+xml")return extension=="svg";
        if(mime_=="image/x-icon" || mime_=="image/vnd.microsoft.icon")return extension=="ico";
        if(mime_=="image/tiff")return extension=="tif"||extension=="tiff";
        return std::string_view(mime_).substr(6)==extension;
      }
      void setSrcset(std::string value) {
        if(value.size()>65536)throw std::invalid_argument("Picture srcset too long");
        std::vector<Candidate> next;
        std::optional<bool> widths;
        std::string_view rest=value;
        for(;;) {
          auto comma=rest.find(',');
          auto entry=detail::pictureTrim(rest.substr(0,comma));
          auto sep=entry.find_first_of(" \t\r\n\f");
          auto uri=entry.substr(0,sep);
          if(uri.empty())throw std::invalid_argument("Empty picture candidate");
          detail::validateImageUri(uri);
          auto descriptor=sep==entry.npos?std::string_view{}:detail::pictureTrim(entry.substr(sep));
          const bool w=descriptor.ends_with("w");
          if(!descriptor.empty()&&!w&&!descriptor.ends_with("x"))throw std::invalid_argument("Expected w or x picture descriptor");
          auto amount=descriptor.empty()?1.:detail::pictureNumber(descriptor.substr(0,descriptor.size()-1));
          if(w && std::trunc(amount)!=amount)throw std::invalid_argument("Picture width must be integral");
          if(widths && *widths!=w)throw std::invalid_argument("Do not mix width and density descriptors");
          widths=w;
          if(std::ranges::any_of(next,[&](const auto& c){return c.amount==amount;}))
            throw std::invalid_argument("Duplicate picture descriptor");
          next.push_back({std::string(uri),amount});
          if(next.size()>128)throw std::invalid_argument("Too many picture candidates");
          if(comma==rest.npos)break;
          rest.remove_prefix(comma+1);
        }
        candidates_=std::move(next);widths_=widths.value_or(false);
      }
      void setMedia(std::string_view rest) {
        std::vector<Condition> next;
        rest=detail::pictureTrim(rest);
        while(!rest.empty()) {
          if(rest.front()!='(')throw std::invalid_argument("Expected parenthesized picture media feature");
          auto end=rest.find(')');
          if(end==rest.npos)throw std::invalid_argument("Unterminated picture media feature");
          auto part=rest.substr(1,end-1);
          auto colon=part.find(':');
          if(colon==part.npos)throw std::invalid_argument("Expected picture media value");
          auto key=detail::pictureTrim(part.substr(0,colon)),value=detail::pictureTrim(part.substr(colon+1));
          if(key=="orientation") {
            if(value!="portrait"&&value!="landscape")throw std::invalid_argument("Invalid picture orientation");
            next.push_back({value=="portrait"?Feature::Portrait:Feature::Landscape});
          } else {
            Feature f;
            if(key=="min-width")f=Feature::MinWidth;
            else if(key=="max-width")f=Feature::MaxWidth;
            else if(key=="min-height")f=Feature::MinHeight;
            else if(key=="max-height")f=Feature::MaxHeight;
            else throw std::invalid_argument("Unsupported picture media feature");
            if(!value.ends_with("px"))throw std::invalid_argument("Picture media size requires px");
            next.push_back({f,detail::pictureNumber(value.substr(0,value.size()-2),true)});
          }
          if(next.size()>16)throw std::invalid_argument("Too many picture media features");
          rest=detail::pictureTrim(rest.substr(end+1));
          if(rest.empty())break;
          if(!rest.starts_with("and") || rest.size()<4 || std::string_view(" \t\r\n\f").find(rest[3])==std::string_view::npos)throw std::invalid_argument("Picture media supports conjunctions only");
          rest=detail::pictureTrim(rest.substr(3));
          if(rest.empty())throw std::invalid_argument("Missing picture media feature");
        }
        conditions_=std::move(next);
      }
      std::vector<Candidate> candidates_;
      std::vector<Condition> conditions_;
      std::optional<double> slot_;
      std::string mime_;
      bool widths_{};
  };

  using Sources=std::vector<Source>;
  namespace detail {
    inline void validatePictureSources(const Sources& sources) {
      if(sources.size()>128)throw std::invalid_argument("Too many Picture sources");
      std::size_t count=0;
      for(const auto& source:sources) {
        if(source.empty())throw std::invalid_argument("Source requires srcset");
        count+=source.count();
        if(count>1024)throw std::invalid_argument("Too many Picture candidates");
      }
    }
    // MIME labels are hints; the existing renderer's resource loader determines
    // which formats are actually decodable. Unsupported resources fall through.
    inline std::vector<std::string> pictureCandidates(const Sources& sources,const std::string& fallback,
      const ViewportMetrics& view) {
      std::vector<std::string> result;
      std::unordered_set<std::string> seen;
      auto add=[&](std::string uri) {
        if(!uri.empty() && seen.insert(uri).second)result.push_back(std::move(uri));
      };
      for(const auto& source:sources)if(source.matches(view))
        for(auto& uri:source.ordered(view))add(std::move(uri));
      add(fallback);
      return result;
    }
  }
}
