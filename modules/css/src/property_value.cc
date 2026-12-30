#include <ladybyte/css/detail/property_value.h>
#include <ladybyte/css/detail/math.h>
#include <ladybyte/css/variables.h>

#include <cmath>
#include <iomanip>
#include <limits>
#include <sstream>

namespace ladybyte::css::detail {
  namespace {
    using K=TokenKind;using T=PropertySyntaxType;using M=PropertyMultiplier;
    bool trivia(K k){return k==K::Comment||k==K::Whitespace;}
    std::string lower(std::string value) {
      for(auto& c:value)if(c>='A'&&c<='Z')c+='a'-'A';
      return value;
    }
    bool reserved(std::string_view name) {
      const auto word=lower(std::string(name));
      return word=="initial"||word=="inherit"||word=="unset"||word=="revert"||word=="revert-layer"||word=="default";
    }
    std::string numeric(double v) {
      std::ostringstream stream;stream.imbue(std::locale::classic());
      stream<<std::setprecision(std::numeric_limits<double>::max_digits10)<<(v==0?0.:v);
      return stream.str();
    }
    std::string_view trimmed(std::string_view v) {
      const auto first=v.find_first_not_of(" \t\r\n\f");
      if(first==v.npos)return {};
      return v.substr(first,v.find_last_not_of(" \t\r\n\f")-first+1);
    }
    std::optional<Token> one(std::string_view source) {
      auto tokens=lex(source);if(!tokens)return {};
      std::optional<Token> result;
      for(const auto& token:*tokens) {
        if(trivia(token.kind)||token.kind==K::End)continue;
        if(result)return {};
        result=token;
      }
      return result;
    }
    // A view into the original balanced token stream for each top-level
    // item; whitespace inside a function never splits the list.
    std::optional<std::vector<std::string_view>> values(std::string_view source,M multiplier) {
      if(multiplier==M::Single)return std::vector<std::string_view>{source};
      auto parsed=lex(source);if(!parsed)return {};
      std::vector<std::string_view> out;
      std::vector<K> closers;
      const auto& tokens=*parsed;
      if(multiplier==M::SpaceList) {
        // CSS component values need not have textual whitespace between
        // them: 1px+2px and consecutive functions are distinct tokens.
        for(size_t i=0;i<tokens.size()&&tokens[i].kind!=K::End;) {
          if(trivia(tokens[i].kind)){++i;continue;}
          if(tokens[i].kind==K::Comma||out.size()>=4096)return {};
          const auto start=static_cast<size_t>(tokens[i].text.data()-source.data());
          auto end=i+1;
          if(tokens[i].kind==K::Identifier&&tokens[end].kind==K::OpenParen) {
            closers.push_back(K::CloseParen);++end;
            while(end<tokens.size()&&!closers.empty()) {
              auto k=tokens[end++].kind;
              if(k==K::OpenParen||k==K::OpenBracket||k==K::OpenBrace)
                closers.push_back(k==K::OpenParen?K::CloseParen:k==K::OpenBracket?K::CloseBracket:K::CloseBrace);
              else if(k==K::CloseParen||k==K::CloseBracket||k==K::CloseBrace) {
                if(closers.back()!=k)return {};
                closers.pop_back();
              } else if(k==K::End)return {};
              if(closers.size()>128)return {};
            }
            if(!closers.empty())return {};
          }
          const auto finish=static_cast<size_t>(tokens[end-1].text.data()-source.data())+tokens[end-1].text.size();
          out.push_back(source.substr(start,finish-start));i=end;
        }
        if(out.empty())return {};
        return out;
      }
      size_t first=0,last=0;
      bool started=false;
      auto emit=[&] {
        if(!started||out.size()>=4096)return false;
        out.push_back(source.substr(first,last-first));
        started=false;return true;
      };
      for(const auto& token:tokens) {
        const auto k=token.kind;
        if(k==K::End)break;
        if(closers.empty()&&(k==K::Comma||trivia(k))) {
          if(k==K::Comma) {
            if(multiplier!=M::CommaList||!emit())return {};
          } else if(multiplier==M::SpaceList&&started) {
            if(!emit())return {};
          }
          continue;
        }
        if(k==K::OpenParen||k==K::OpenBracket||k==K::OpenBrace) {
          closers.push_back(k==K::OpenParen?K::CloseParen:k==K::OpenBracket?K::CloseBracket:K::CloseBrace);
          if(closers.size()>128)return {};
        } else if(k==K::CloseParen||k==K::CloseBracket||k==K::CloseBrace) {
          if(closers.empty()||closers.back()!=k)return {};
          closers.pop_back();
        }
        const auto offset=static_cast<size_t>(token.text.data()-source.data());
        if(!started){first=offset;started=true;}
        last=offset+token.text.size();
      }
      if(!closers.empty())return {};
      if(started){if(!emit())return {};}
      else if(multiplier==M::CommaList)return {}; // trailing comma
      if(out.empty())return {};
      return out;
    }
    struct Dimension {double value{};std::string unit;};
    std::optional<Dimension> dimension(const Token& token) {
      if(token.kind!=K::Dimension)return {};
      auto text=token.text;
      if(text.starts_with('+'))text.remove_prefix(1);
      const auto digit=[](char c){return c>='0'&&c<='9';};
      size_t i=text.starts_with('-')?1:0;
      while(i<text.size()&&digit(text[i]))++i;
      if(i+1<text.size()&&text[i]=='.'&&digit(text[i+1])) {
        ++i;while(i<text.size()&&digit(text[i]))++i;
      }
      if(i<text.size()&&(text[i]=='e'||text[i]=='E')) {
        auto j=i+1;if(j<text.size()&&(text[j]=='+'||text[j]=='-'))++j;
        if(j<text.size()&&digit(text[j])){i=j;while(i<text.size()&&digit(text[i]))++i;}
      }
      auto unit=identifierName(text.substr(i));double n{};
      if(!unit||!number(text.substr(0,i),n))return {};
      return Dimension{n,lower(*unit)};
    }
    bool independent(std::string_view source) {
      if(hasSubstitution(source))return false;
      auto tokens=lex(source);if(!tokens)return false;
      for(const auto& token:*tokens)if(token.kind==K::Dimension) {
        auto parsed=dimension(token);
        if(!parsed)return false;
        const auto& unit=parsed->unit;
        // Font metrics and container query units require computed properties
        // of a specific originating element. Viewport units don't.
        if(unit=="em"||unit=="rem"||unit=="ex"||unit=="rex"||unit=="ch"||unit=="rch"||
          unit=="cap"||unit=="rcap"||unit=="ic"||unit=="ric"||unit=="lh"||unit=="rlh"||unit.starts_with("cq"))
          return false;
      }
      return true;
    }
    std::optional<std::string> retainedLength(std::string_view source,const LengthContext& context) {
      auto tokens=lex(source);if(!tokens)return {};
      std::string result;
      for(const auto& token:*tokens) {
        if(token.kind==K::Dimension) {
          if(auto length=parseLength(token.text)) {
            auto pixels=resolveLengthDouble(*length,context);if(!pixels)return {};
            result+=numeric(*pixels)+"px";continue;
          }
        }
        if(token.kind==K::Comment)result+=' ';
        else result+=token.text;
      }
      return result;
    }
    std::optional<std::string> scalar(const PropertySyntaxComponent& type,std::string_view source,const LengthContext& context) {
      source=trimmed(source);
      if(source.empty())return {};
      auto simple=one(source);
      const auto kind=type.type;
      if(kind==T::Literal||kind==T::CustomIdent) {
        if(!simple||simple->kind!=K::Identifier)return {};
        auto decoded=identifierName(simple->text);
        if(!decoded||reserved(*decoded)||(kind==T::Literal&&*decoded!=type.literal))return {};
        return std::string(simple->text);
      }
      if(kind==T::String) {
        if(!simple||simple->kind!=K::String||!stringValue(simple->text))return {};
        return std::string(simple->text);
      }
      if(kind==T::Time||kind==T::Resolution) {
        // Literal dimensions can already be canonicalized. Typed math for
        // time/resolution requires those dimensions in the shared math algebra.
        if(!simple)return {};
        auto val=dimension(*simple);if(!val)return {};
        auto n=val->value;
        if(kind==T::Time) {
          if(val->unit=="ms")n/=1000.;
          else if(val->unit!="s")return {};
          return numeric(n)+"s";
        }
        if(n<0)return {};
        if(val->unit=="dpi")n/=96.;
        else if(val->unit=="dpcm")n*=2.54/96.;
        else if(val->unit!="dppx"&&val->unit!="x")return {};
        return numeric(n)+"dppx";
      }
      if(kind!=T::Length&&kind!=T::LengthPercentage&&kind!=T::Percentage&&
         kind!=T::Angle&&kind!=T::Number&&kind!=T::Integer)return {};
      // Unitless literal zero is a length; calc(0) is still a number.
      if((kind==T::Length||kind==T::LengthPercentage)&&simple&&simple->kind==K::Number) {
        auto text=simple->text;if(text.starts_with('+'))text.remove_prefix(1);
        double n{};if(number(text,n)&&n==0)return "0px";
      }
      auto refs=context;refs.percentage.reset();
      std::optional<MathValue> computed;
      if(simple) {
        if(simple->kind==K::Number) {
          auto text=simple->text;if(text.starts_with('+'))text.remove_prefix(1);
          double n{};if(number(text,n))computed=MathValue{MathKind::Number,n};
        } else if(simple->kind==K::Dimension||simple->kind==K::Percentage) {
          if(auto angle=angleRadians(simple->text))computed=MathValue{MathKind::Angle,*angle};
          else if(auto length=parseLength(simple->text)) {
            if(length->unit==LengthUnit::Percent)computed=MathValue{MathKind::Percentage,length->value};
            else if(auto pixels=resolveLengthDouble(*length,refs))computed=MathValue{MathKind::Length,*pixels};
          }
        }
      } else computed=evaluateMath(source,refs,kind==T::LengthPercentage);
      if(!computed)return {};
      using MK=MathKind;
      const auto n=computed->value;
      if(kind==T::Length||kind==T::LengthPercentage) {
        if(computed->kind==MK::Length) {
          if(!computed->expression.instructions.empty())return retainedLength(source,refs);
          return numeric(n)+"px";
        }
        if(kind==T::LengthPercentage&&computed->kind==MK::Percentage)return numeric(n)+"%";
        return {};
      }
      if(kind==T::Percentage)return computed->kind==MK::Percentage?std::optional(numeric(n)+"%"):std::nullopt;
      if(kind==T::Angle)return computed->kind==MK::Angle?std::optional(numeric(n*180./std::numbers::pi_v<double>)+"deg"):std::nullopt;
      if(computed->kind!=MK::Number)return {};
      if(kind==T::Integer) {
        if(simple&&(simple->kind!=K::Number||simple->text.find_first_of(".eE")!=std::string_view::npos))return {};
        std::ostringstream stream;stream.imbue(std::locale::classic());
        const auto rounded=std::floor(n+.5);
        stream<<std::fixed<<std::setprecision(0)<<(rounded==0?0.:rounded);
        return stream.str();
      }
      return numeric(n);
    }
  }

  std::optional<std::string> computeRegisteredPrimitive(const PropertyRegistrationCandidate& property,
      std::string_view source,bool initial,const LengthContext& context) {
    if(source.size()>1024*1024)return {};
    if(property.syntax.universal)return lex(source)?std::optional(std::string(source)):std::nullopt;
    if(initial&&!independent(source))return {};
    for(const auto& type:property.syntax.alternatives) {
      auto items=values(source,type.multiplier);if(!items)continue;
      std::string result;bool valid=true;
      for(auto item:*items) {
        auto value=scalar(type,item,context);
        if(!value){valid=false;break;}
        if(!result.empty())result+=type.multiplier==M::CommaList?", ":" ";
        if(result.size()+value->size()>1024*1024){valid=false;break;}
        result+=*value;
      }
      if(valid)return result;
    }
    return {};
  }
}
