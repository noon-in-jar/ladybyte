#pragma once
#include <ladybyte/css/detail/length.h>
#include <ladybyte/css/variables.h>

#include <cmath>
#include <utility>
#include <vector>

namespace ladybyte::css::detail {
  // A percentage remains a percentage until its owner supplies a basis.
  // This evaluator never manufactures a containing-block dimension.
  enum class MathKind { Number, Length, Percentage };
  struct MathValue {
    MathKind kind{};
    double value{}; // logical px for Length, percentage points for Percentage
  };

  inline bool mathFunction(std::string_view name) {
    auto decoded=css::identifierName(name);
    if(!decoded)return false;
    for(char& c:*decoded)if(c>='A'&&c<='Z')c+='a'-'A';
    return *decoded=="calc"||*decoded=="min"||*decoded=="max"||*decoded=="clamp";
  }

  /// Parse calc-sum/product/value using the CSS lexer (not a token split
  /// on punctuation). Supported types: number, length and percentage;
  /// dimensional products and dimensional divisors are not supported yet.
  /// Arbitrary nesting and argument counts are bounded before evaluation.
  inline std::optional<MathValue> evaluateMath(std::string_view source,const LengthContext& context={}) {
    using K=TokenKind;using V=MathValue;using Kind=MathKind;
    if(source.size()>65536)return {};
    auto lexed=lex(source);
    if(!lexed||lexed->size()>4096)return {};
    struct Part {Token token;bool spaceBefore;};
    std::vector<Part> input;
    bool space=false;
    for(const auto& token:*lexed) {
      if(token.kind==K::Whitespace){space=true;continue;}
      if(token.kind==K::Comment)continue;
      input.push_back({token,space});space=false;
    }
    struct Parser {
      const std::vector<Part>& input;
      const LengthContext& context;
      size_t i{},terms{};
      const Part& peek()const {return input[i];}
      bool take(K kind) {if(peek().token.kind!=kind)return false;++i;return true;}
      bool op(std::string_view name)const {return peek().token.kind==K::Delimiter&&peek().token.text==name;}
      static std::optional<V> checked(Kind kind,double value) {
        return std::isfinite(value)?std::optional(V{kind,value}):std::nullopt;
      }
      bool compatible(V& a,V& b)const {
        if(a.kind==b.kind)return true;
        if(a.kind==Kind::Number||b.kind==Kind::Number)return false;
        if(!context.percentage||!std::isfinite(*context.percentage)||*context.percentage<0)return false;
        auto convert=[&](V& v) {
          if(v.kind==Kind::Percentage){v.kind=Kind::Length;v.value=v.value/100.0 * *context.percentage;}
          return std::isfinite(v.value);
        };
        return convert(a)&&convert(b);
      }
      std::optional<V> atom(unsigned depth) {
        if(depth>64||++terms>1024)return {};
        const auto token=peek().token;
        if(take(K::OpenParen)) {
          auto v=sum(depth+1);return v&&take(K::CloseParen)?v:std::nullopt;
        }
        if(token.kind==K::Identifier) {
          auto name=css::identifierName(token.text);
          if(!name||!mathFunction(token.text))return {};
          for(char& c:*name)if(c>='A'&&c<='Z')c+='a'-'A';
          ++i;
          // Function name and opening '(' are adjacent CSS tokens.
          if(peek().token.range.begin.offset!=token.range.end.offset||!take(K::OpenParen))return {};
          auto result=sum(depth+1);if(!result)return {};
          if(*name=="calc")return take(K::CloseParen)?result:std::nullopt;
          if(*name=="clamp") {
            if(!take(K::Comma))return {};
            auto middle=sum(depth+1);
            if(!middle||!take(K::Comma))return {};
            auto high=sum(depth+1);
            if(!high||!take(K::CloseParen)||!compatible(*result,*middle)
               ||!compatible(*middle,*high)||!compatible(*result,*middle))return {};
            return checked(result->kind,std::max(result->value,std::min(middle->value,high->value)));
          }
          size_t args=1;
          while(take(K::Comma)) {
            if(++args>128)return {};
            auto next=sum(depth+1);
            if(!next||!compatible(*result,*next))return {};
            result->value=*name=="min"?std::min(result->value,next->value):std::max(result->value,next->value);
          }
          return take(K::CloseParen)?result:std::nullopt;
        }
        if(token.kind==K::Number) {
          ++i;auto value=token.text;if(value.starts_with('+'))value.remove_prefix(1);
          double n{};return number(value,n)?checked(Kind::Number,n):std::nullopt;
        }
        if(token.kind!=K::Dimension&&token.kind!=K::Percentage)return {};
        ++i;
        auto length=parseLength(token.text);if(!length)return {};
        if(length->unit==LengthUnit::Percent)return checked(Kind::Percentage,length->value);
        auto pixels=resolveLengthDouble(*length,context);
        return pixels?checked(Kind::Length,*pixels):std::nullopt;
      }
      std::optional<V> product(unsigned depth) {
        auto a=atom(depth);if(!a)return {};
        while(op("*")||op("/")) {
          const bool divide=op("/");++i;
          auto b=atom(depth);if(!b)return {};
          if(divide) {
            if(b->kind!=Kind::Number||b->value==0)return {};
            a=checked(a->kind,a->value/b->value);
          } else {
            if(a->kind!=Kind::Number&&b->kind!=Kind::Number)return {};
            a=checked(a->kind==Kind::Number?b->kind:a->kind,a->value*b->value);
          }
          if(!a)return {};
        }
        return a;
      }
      std::optional<V> sum(unsigned depth) {
        auto a=product(depth);if(!a)return {};
        while(op("+")||op("-")) {
          const bool minus=op("-");
          // The lexer already absorbs adjacent signs into numeric tokens;
          // explicit binary + and - additionally require whitespace.
          if(!peek().spaceBefore)return {};
          ++i;if(!peek().spaceBefore)return {};
          auto b=product(depth);if(!b||!compatible(*a,*b))return {};
          a=checked(a->kind,a->value+(minus?-b->value:b->value));
          if(!a)return {};
        }
        return a;
      }
    };
    if(input.empty()||input.front().token.kind!=K::Identifier||!mathFunction(input.front().token.text))return {};
    Parser parser{input,context};
    auto result=parser.atom(0);
    if(!result||parser.peek().token.kind!=K::End)return {};
    return result;
  }

  /// Resolve an ordinary CSS length or length-valued math expression.
  /// Unitless zero is accepted only as an ordinary length, not as calc(0).
  inline std::optional<float> evaluatedLength(std::string_view source,const LengthContext& context={}) {
    if(auto simple=parseLength(source))return resolveLength(*simple,context);
    auto value=evaluateMath(source,context);if(!value||value->kind==MathKind::Number)return {};
    if(value->kind==MathKind::Percentage) {
      if(!context.percentage||*context.percentage<0)return {};
      value->value=value->value/100.0 * *context.percentage;
    }
    if(!std::isfinite(value->value)||std::abs(value->value)>std::numeric_limits<float>::max())return {};
    return float(value->value);
  }
}
