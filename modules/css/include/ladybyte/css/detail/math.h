#pragma once
#include <ladybyte/css/detail/length.h>
#include <ladybyte/css/variables.h>

#include <cmath>
#include <numbers>
#include <span>
#include <utility>
#include <vector>

namespace ladybyte::css::detail {
  // A percentage remains a percentage until its owner supplies a basis.
  // This evaluator never manufactures a containing-block dimension.
  enum class MathKind { Number, Length, Percentage, Angle, Time, Resolution, Compound };
  // Compact postorder program emitted only for genuinely mixed lengths.
  // Non-percentage leaves have already been resolved at computed-value time.
  enum class LengthOp { Constant, Fraction, Add, Subtract, Multiply, Divide, Min, Max,
    Abs, Sign, Hypot, RoundNearest, RoundUp, RoundDown, RoundZero, Mod, Rem, Pow, Sqrt, LogNatural, LogBase, Exp, Sin, Cos, Tan, Asin, Acos, Atan, Atan2 };
  inline bool unaryMathOp(LengthOp op) {
    return op==LengthOp::Abs||op==LengthOp::Sign||op==LengthOp::Sqrt||op==LengthOp::LogNatural||op==LengthOp::Exp||
      op==LengthOp::Sin||op==LengthOp::Cos||op==LengthOp::Tan||op==LengthOp::Asin||op==LengthOp::Acos||op==LengthOp::Atan;
  }
  // Use one operation implementation for constant folding and the retained
  // expression VM. Special values may participate inside a calculation;
  // only the outer result normalizes NaN and signed zero. Infinity range
  // handling remains separate. CSS NaN is infectious even for pow and hypot.
  inline std::optional<double> mathOperation(LengthOp op,double a,double b=0) {
    constexpr double nan=std::numeric_limits<double>::quiet_NaN();
    constexpr double inf=std::numeric_limits<double>::infinity();
    if(op==LengthOp::Constant||op==LengthOp::Fraction)return {};
    if(std::isnan(a)||(!unaryMathOp(op)&&std::isnan(b)))return nan;
    double value{};
    switch(op) {
      case LengthOp::Add:value=a+b;break;
      case LengthOp::Subtract:value=a-b;break;
      case LengthOp::Multiply:value=a*b;break;
      case LengthOp::Divide:
        if(b==0)return a==0?nan:std::copysign(inf,std::signbit(a)!=std::signbit(b)?-1.0:1.0);
        if(std::isinf(a)&&std::isinf(b))return nan;
        value=a/b;break;
      case LengthOp::Min:
        value=a==0&&b==0?std::copysign(0.0,(std::signbit(a)||std::signbit(b))?-1.0:1.0):std::min(a,b);break;
      case LengthOp::Max:
        value=a==0&&b==0?std::copysign(0.0,(std::signbit(a)&&std::signbit(b))?-1.0:1.0):std::max(a,b);break;
      case LengthOp::Abs:value=std::abs(a);break;
      case LengthOp::Sign:value=a==0?a:std::copysign(1.0,a);break;
      case LengthOp::Hypot:value=std::hypot(a,b);break;
      case LengthOp::Pow:
        if(std::abs(a)==1&&std::isinf(b))return nan;
        value=std::pow(a,b);break;
      case LengthOp::Sqrt:if(a<0)return nan;value=std::sqrt(a);break;
      case LengthOp::LogNatural:
        if(a<0)return nan;
        if(a==0)return -inf;
        value=std::log(a);break;
      case LengthOp::LogBase:
        if(a<0||b<=0||b==1)return nan;
        if(a==0)return -inf;
        if(a==1)return 0.0;
        if(std::isinf(a))return inf;
        value=std::log(a)/std::log(b);break;
      case LengthOp::Exp:value=std::exp(a);break;
      case LengthOp::Sin:if(std::isinf(a))return nan;value=std::sin(a);break;
      case LengthOp::Cos:if(std::isinf(a))return nan;value=std::cos(a);break;
      case LengthOp::Tan:if(std::isinf(a))return nan;value=std::tan(a);break;
      case LengthOp::Asin:if(a<-1||a>1)return nan;value=std::asin(a);break;
      case LengthOp::Acos:if(a<-1||a>1)return nan;value=std::acos(a);break;
      case LengthOp::Atan:value=std::atan(a);break;
      // atan2's signed-zero endpoint table specifies -pi for -0/-X.
      case LengthOp::Atan2:value=std::atan2(a,b);break;
      case LengthOp::Mod: case LengthOp::Rem:
        if(b==0||std::isinf(a))return nan;
        if(std::isinf(b)) {
          if(op==LengthOp::Mod&&std::signbit(a)!=std::signbit(b))return nan;
          return a;
        }
        value=std::fmod(a,b);
        if(op==LengthOp::Mod) {
          if(value==0)value=std::copysign(0.0,b);
          else if(std::signbit(value)!=std::signbit(b))value+=b;
        }
        break;
      case LengthOp::RoundNearest:case LengthOp::RoundUp:case LengthOp::RoundDown:case LengthOp::RoundZero: {
        const double step=std::abs(b);
        if(step==0||(std::isinf(a)&&std::isinf(step)))return nan;
        if(std::isinf(a))return a;
        if(std::isinf(step)) {
          if(op==LengthOp::RoundUp&&a>0)return inf;
          if(op==LengthOp::RoundDown&&a<0)return -inf;
          return std::copysign(0.0,a);
        }
        // Remainder avoids overflow from forming A/B at extreme scales.
        const double remainder=std::fmod(a,step);
        if(remainder==0)return a;
        const double down=remainder>0?remainder:step+remainder;
        const double up=remainder<0?-remainder:step-remainder;
        bool chooseUpper=op==LengthOp::RoundUp||
          (op==LengthOp::RoundZero&&a<0)||
          (op==LengthOp::RoundNearest&&up<=down);
        value=chooseUpper?a+up:a-down;
        if(value==0)value=std::copysign(0.0,a);
        break;
      }
      default:return {};
    }
    return value;
  }
  // CSS censors NaN and signed zero only at the outermost calculation
  // boundary. A retained tree reaches that boundary at used-value time.
  struct MathRange {
    double minimum{},maximum{};
  };
  inline std::optional<double> normalizedMathResult(double value,std::optional<MathRange> range={}) {
    if(value==0||std::isnan(value))value=0.0;
    if(range) {
      if(!std::isfinite(range->minimum)||!std::isfinite(range->maximum)||range->minimum>range->maximum)return {};
      return std::clamp(value,range->minimum,range->maximum);
    }
    if(std::isinf(value))return {};
    return value;
  }
  struct LengthInstruction {
    LengthOp op{};
    double value{};
    bool operator==(const LengthInstruction& other) const {
      if(op!=other.op)return false;
      if(std::isnan(value)&&std::isnan(other.value))return true;
      if(value==0&&other.value==0)return std::signbit(value)==std::signbit(other.value);
      return value==other.value;
    }
  };
  struct LengthExpression {
    std::vector<LengthInstruction> instructions;
    bool operator==(const LengthExpression&)const=default;
    std::optional<double> resolve(double basis,std::optional<MathRange> range={})const {
      if(!std::isfinite(basis)||basis<0||instructions.empty()||instructions.size()>4096)return {};
      std::vector<double> stack;
      stack.reserve(instructions.size());
      for(const auto& term:instructions) {
        double value{};
        if(term.op==LengthOp::Constant)value=term.value;
        else if(term.op==LengthOp::Fraction)value=term.value*basis;
        else {
          const bool unary=unaryMathOp(term.op);
          if(stack.size()<(unary?1u:2u))return {};
          double b{};
          if(!unary){b=stack.back();stack.pop_back();}
          const auto a=stack.back();stack.pop_back();
          const auto result=mathOperation(term.op,a,b);if(!result)return {};
          value=*result;
        }
        stack.push_back(value);
      }
      return stack.size()==1?normalizedMathResult(stack.front(),range):std::nullopt;
    }
  };
  // Only calculations may temporarily carry compound dimensions. At the
  // public result boundary, the exponents must reduce to a supported type.
  struct DimensionPowers {
    int length{},angle{},percentage{},time{},resolution{};
    bool operator==(const DimensionPowers&)const=default;
  };
  struct MathValue {
    MathKind kind{};
    double value{}; // canonical logical px, percentage points, radians, seconds or dppx
    LengthExpression expression; // nonempty only when a layout basis is required
    DimensionPowers powers; // meaningful only for Compound
  };
  inline DimensionPowers dimensionPowers(const MathValue& v) {
    if(v.kind==MathKind::Length)return {1,0};
    if(v.kind==MathKind::Angle)return {0,1};
    if(v.kind==MathKind::Percentage)return {0,0,1};
    if(v.kind==MathKind::Time)return {0,0,0,1};
    if(v.kind==MathKind::Resolution)return {0,0,0,0,1};
    if(v.kind==MathKind::Compound)return v.powers;
    return {};
  }
  inline MathKind dimensionKind(DimensionPowers p) {
    if(p==DimensionPowers{})return MathKind::Number;
    if(p==DimensionPowers{1,0})return MathKind::Length;
    if(p==DimensionPowers{0,1})return MathKind::Angle;
    if(p==DimensionPowers{0,0,1})return MathKind::Percentage;
    if(p==DimensionPowers{0,0,0,1})return MathKind::Time;
    if(p==DimensionPowers{0,0,0,0,1})return MathKind::Resolution;
    return MathKind::Compound;
  }

  inline bool mathFunction(std::string_view name) {
    auto decoded=css::identifierName(name);
    if(!decoded)return false;
    for(char& c:*decoded)if(c>='A'&&c<='Z')c+='a'-'A';
    return *decoded=="calc"||*decoded=="min"||*decoded=="max"||*decoded=="clamp"||
      *decoded=="abs"||*decoded=="sign"||*decoded=="hypot"||*decoded=="round"||
      *decoded=="mod"||*decoded=="rem"||*decoded=="pow"||*decoded=="sqrt"||
      *decoded=="log"||*decoded=="exp"||*decoded=="sin"||*decoded=="cos"||*decoded=="tan"||
      *decoded=="asin"||*decoded=="acos"||*decoded=="atan"||*decoded=="atan2";
  }

  // The lexer has already validated this as a dimension token. Locate the
  // numeric prefix without locale-sensitive parsing or consuming unit escapes.
  struct NumericDimension { double magnitude{};std::string unit; };
  inline std::optional<NumericDimension> numericDimension(std::string_view value) {
    if(value.starts_with('+'))value.remove_prefix(1);
    auto digit=[](char c){return c>='0'&&c<='9';};
    size_t i=value.starts_with('-')?1:0;
    while(i<value.size()&&digit(value[i]))++i;
    if(i+1<value.size()&&value[i]=='.'&&digit(value[i+1])) {
      ++i;while(i<value.size()&&digit(value[i]))++i;
    }
    if(i<value.size()&&(value[i]=='e'||value[i]=='E')) {
      size_t j=i+1;if(j<value.size()&&(value[j]=='+'||value[j]=='-'))++j;
      if(j<value.size()&&digit(value[j])){i=j;while(i<value.size()&&digit(value[i]))++i;}
    }
    auto suffix=css::identifierName(value.substr(i));if(!suffix)return {};
    for(char& c:*suffix)if(c>='A'&&c<='Z')c+='a'-'A';
    double n{};if(!number(value.substr(0,i),n))return {};
    return NumericDimension{n==0?0.:n,std::move(*suffix)};
  }

  inline std::optional<double> angleRadians(std::string_view value) {
    auto parsed=numericDimension(value);if(!parsed)return {};
    const auto* suffix=&parsed->unit;
    constexpr double pi=std::numbers::pi_v<double>;
    double factor{};
    if(*suffix=="deg")factor=pi/180;
    else if(*suffix=="grad")factor=pi/200;
    else if(*suffix=="rad")factor=1;
    else if(*suffix=="turn")factor=2*pi;
    else return {};
    const double radians=parsed->magnitude*factor;
    return std::isfinite(radians)?std::optional(radians):std::nullopt;
  }

  inline std::optional<MathValue> timeOrResolution(std::string_view value) {
    auto dim=numericDimension(value);if(!dim)return {};
    const auto& unit=dim->unit;
    if(unit=="s"||unit=="ms")return MathValue{MathKind::Time,dim->magnitude/(unit=="ms"?1000.:1.)};
    if(unit=="dpi")return MathValue{MathKind::Resolution,dim->magnitude/96.};
    if(unit=="dpcm")return MathValue{MathKind::Resolution,dim->magnitude*(2.54/96.)};
    if(unit=="dppx"||unit=="x")return MathValue{MathKind::Resolution,dim->magnitude};
    return {};
  }

  /// Parse calc-sum/product/value using the CSS lexer (not a token split
  /// on punctuation). Supported types: number, length, percentage, angle, time and resolution;
  /// integer-exponent compound products and inverses may appear inside
  /// calculations but must cancel to a supported final type.
  /// Arbitrary nesting and argument counts are bounded before evaluation.
  struct MathEvaluationOptions {
    // Colors resolve percentages against their channel range, not a length.
    bool independentPercentages{};
    // The consuming grammar applies its own range/nonfinite policy.
    bool preserveInfinity{};
    // Relative colors expose a bounded set of origin-channel identifiers
    // as numbers. Other callers leave this empty.
    std::span<const std::pair<std::string_view,double>> numbers{};
  };
  inline std::optional<MathValue> evaluateMath(std::string_view source,const LengthContext& context={},bool retainMixed=false,
      std::optional<MathRange> range={},MathEvaluationOptions options={}) {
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
      bool retainMixed{};
      bool independentPercentages{};
      std::span<const std::pair<std::string_view,double>> numbers;
      size_t i{},terms{};
      const Part& peek()const {return input[i];}
      bool take(K kind) {if(peek().token.kind!=kind)return false;++i;return true;}
      bool op(std::string_view name)const {return peek().token.kind==K::Delimiter&&peek().token.text==name;}
      static std::optional<V> checked(Kind kind,double value,DimensionPowers powers={}) {
        return V{kind,value,{},kind==Kind::Compound?powers:DimensionPowers{}};
      }
      bool toLength(V& v)const {
        if(v.kind!=Kind::Percentage)return v.kind==Kind::Length;
        if(independentPercentages)return false;
        v.kind=Kind::Length;
        if(context.percentage) {
          if(!std::isfinite(*context.percentage)||*context.percentage<0)return false;
          v.value=v.value/100.0 * *context.percentage;
        } else if(retainMixed) {
          v.expression.instructions.push_back({LengthOp::Fraction,v.value/100.0});
          v.value=0;
        } else return false;
        return true;
      }
      bool compatible(V& a,V& b)const {
        if(a.kind==b.kind)return a.kind!=Kind::Compound||a.powers==b.powers;
        if(a.kind==Kind::Number||b.kind==Kind::Number||a.kind==Kind::Angle||b.kind==Kind::Angle||
           a.kind==Kind::Compound||b.kind==Kind::Compound)return false;
        return toLength(a)&&toLength(b);
      }
      static std::optional<V> unary(V a,Kind kind,LengthOp op) {
        if(!a.expression.instructions.empty()) {
          if(a.expression.instructions.size()>=4096)return {};
          a.expression.instructions.push_back({op});a.kind=kind;a.value=0;
          if(kind!=Kind::Compound)a.powers={};
          return a;
        }
        const auto value=mathOperation(op,a.value);
        return value?checked(kind,*value,a.powers):std::nullopt;
      }
      static std::optional<V> binary(V a,V b,Kind kind,LengthOp op,std::optional<DimensionPowers> outputPowers={}) {
        const auto powers=kind==Kind::Compound?outputPowers.value_or(a.powers):DimensionPowers{};
        if(!a.expression.instructions.empty()||!b.expression.instructions.empty()) {
          // A length expression never contains a bare percentage: compatible()
          // converts it into a fractional reference leaf first.
          if(a.expression.instructions.empty())a.expression.instructions.push_back({LengthOp::Constant,a.value});
          if(b.expression.instructions.empty())a.expression.instructions.push_back({LengthOp::Constant,b.value});
          if(a.expression.instructions.size()+b.expression.instructions.size()+1>4096)return {};
          a.expression.instructions.insert(a.expression.instructions.end(),b.expression.instructions.begin(),b.expression.instructions.end());
          a.expression.instructions.push_back({op});
          a.kind=kind;a.value=0;a.powers=powers;return a;
        }
        const auto value=mathOperation(op,a.value,b.value);
        return value?checked(kind,*value,powers):std::nullopt;
      }
      std::optional<V> atom(unsigned depth) {
        if(depth>64||++terms>1024)return {};
        const auto token=peek().token;
        if(take(K::OpenParen)) {
          auto v=sum(depth+1);return v&&take(K::CloseParen)?v:std::nullopt;
        }
        if(token.kind==K::Identifier) {
          auto name=css::identifierName(token.text);
          if(!name)return {};
          for(char& c:*name)if(c>='A'&&c<='Z')c+='a'-'A';
          ++i;
          // Bare finite constants are permitted in a calculation only. The
          // entry point below still requires an actual math function.
          if(*name=="pi")return checked(Kind::Number,std::numbers::pi_v<double>);
          if(*name=="e")return checked(Kind::Number,std::numbers::e_v<double>);
          if(*name=="infinity")return checked(Kind::Number,std::numeric_limits<double>::infinity());
          if(*name=="-infinity")return checked(Kind::Number,-std::numeric_limits<double>::infinity());
          if(*name=="nan")return checked(Kind::Number,std::numeric_limits<double>::quiet_NaN());
          for(auto [key,value]:numbers)if(*name==key)return checked(Kind::Number,value);
          if(!mathFunction(token.text))return {};
          // Function name and opening '(' are adjacent CSS tokens.
          if(peek().token.range.begin.offset!=token.range.end.offset||!take(K::OpenParen))return {};
          LengthOp rounding=LengthOp::RoundNearest;
          if(*name=="round"&&peek().token.kind==K::Identifier) {
            if(auto strategy=css::identifierName(peek().token.text)) {
              for(char& c:*strategy)if(c>='A'&&c<='Z')c+='a'-'A';
              if(*strategy=="nearest"||*strategy=="up"||*strategy=="down"||*strategy=="to-zero") {
                rounding=*strategy=="up"?LengthOp::RoundUp:*strategy=="down"?LengthOp::RoundDown:
                  *strategy=="to-zero"?LengthOp::RoundZero:LengthOp::RoundNearest;
                ++i;if(!take(K::Comma))return {};
              }
            }
          }
          if(*name=="clamp") {
            // 'none' is a bound omission, not a numeric sentinel. Keep
            // the remaining operands typed, including deferred lengths.
            auto takeNone=[&] {
              if(peek().token.kind!=K::Identifier)return false;
              auto bound=css::identifierName(peek().token.text);if(!bound)return false;
              for(char& c:*bound)if(c>='A'&&c<='Z')c+='a'-'A';
              if(*bound!="none")return false;
              ++i;return true;
            };
            std::optional<V> low,high;
            if(!takeNone()) {low=sum(depth+1);if(!low)return {};}
            if(!take(K::Comma))return {};
            auto middle=sum(depth+1);
            if(!middle||!take(K::Comma))return {};
            if(!takeNone()) {high=sum(depth+1);if(!high)return {};}
            if(!take(K::CloseParen))return {};
            // The high bound can promote a percentage center to a
            // length, so recheck the low bound after that conversion.
            if(low&&!compatible(*low,*middle))return {};
            if(high&&!compatible(*middle,*high))return {};
            if(low&&!compatible(*low,*middle))return {};
            const auto kind=middle->kind;
            if(high)middle=binary(std::move(*middle),std::move(*high),kind,LengthOp::Min);
            if(!middle)return {};
            if(low)return binary(std::move(*low),std::move(*middle),kind,LengthOp::Max);
            return middle;
          }
          auto result=sum(depth+1);if(!result)return {};
          if(*name=="abs"||*name=="sign") {
            if(!take(K::CloseParen))return {};
            if(!independentPercentages&&*name=="sign"&&result->kind==Kind::Percentage&&!toLength(*result))return {};
            const auto kind=*name=="sign"?Kind::Number:result->kind;
            return unary(std::move(*result),kind,*name=="sign"?LengthOp::Sign:LengthOp::Abs);
          }
          if(*name=="sin"||*name=="cos"||*name=="tan") {
            if((result->kind!=Kind::Number&&result->kind!=Kind::Angle)||!take(K::CloseParen))return {};
            return unary(std::move(*result),Kind::Number,
              *name=="sin"?LengthOp::Sin:*name=="cos"?LengthOp::Cos:LengthOp::Tan);
          }
          if(*name=="asin"||*name=="acos"||*name=="atan") {
            if(result->kind!=Kind::Number||!take(K::CloseParen))return {};
            return unary(std::move(*result),Kind::Angle,
              *name=="asin"?LengthOp::Asin:*name=="acos"?LengthOp::Acos:LengthOp::Atan);
          }
          if(*name=="atan2") {
            if(!take(K::Comma))return {};
            auto second=sum(depth+1);
            if(!second||!take(K::CloseParen)||!compatible(*result,*second))return {};
            // Even two percentages need their actual reference: at zero
            // basis they become signed zeros, not their authored ratio.
            if(!independentPercentages&&result->kind==Kind::Percentage&&(!toLength(*result)||!toLength(*second)))return {};
            return binary(std::move(*result),std::move(*second),Kind::Angle,LengthOp::Atan2);
          }
          if(*name=="pow"||*name=="sqrt"||*name=="log"||*name=="exp") {
            if(result->kind!=Kind::Number)return {};
            if(*name=="pow"||(*name=="log"&&peek().token.kind==K::Comma)) {
              if(!take(K::Comma))return {};
              auto second=sum(depth+1);
              if(!second||second->kind!=Kind::Number||!take(K::CloseParen))return {};
              return binary(std::move(*result),std::move(*second),Kind::Number,
                *name=="pow"?LengthOp::Pow:LengthOp::LogBase);
            }
            if(!take(K::CloseParen))return {};
            return unary(std::move(*result),Kind::Number,
              *name=="sqrt"?LengthOp::Sqrt:*name=="log"?LengthOp::LogNatural:LengthOp::Exp);
          }
          if(*name=="round"||*name=="mod"||*name=="rem") {
            auto step=take(K::Comma)?sum(depth+1):
              (*name=="round"&&result->kind==Kind::Number?std::optional(V{Kind::Number,1.0}):std::nullopt);
            if(!step||!take(K::CloseParen)||!compatible(*result,*step))return {};
            // A percentage step can become zero in a definite zero box.
            // Retain both percentages rather than fold away that case.
            if(!independentPercentages&&result->kind==Kind::Percentage&&(!toLength(*result)||!toLength(*step)))return {};
            const auto kind=result->kind;
            return binary(std::move(*result),std::move(*step),kind,
              *name=="round"?rounding:*name=="mod"?LengthOp::Mod:LengthOp::Rem);
          }
          if(*name=="hypot") {
            // hypot with one operand is absolute value.
            const auto kind=result->kind;
            result=unary(std::move(*result),kind,LengthOp::Abs);
            if(!result)return {};
          }
          if(*name=="calc")return take(K::CloseParen)?result:std::nullopt;
          size_t args=1;
          while(take(K::Comma)) {
            if(++args>128)return {};
            auto next=sum(depth+1);
            if(!next||!compatible(*result,*next))return {};
            const auto kind=result->kind;
            result=binary(std::move(*result),std::move(*next),kind,*name=="hypot"?LengthOp::Hypot:*name=="min"?LengthOp::Min:LengthOp::Max);
            if(!result)return {};
          }
          return take(K::CloseParen)?result:std::nullopt;
        }
        if(token.kind==K::Number) {
          ++i;auto value=token.text;if(value.starts_with('+'))value.remove_prefix(1);
          double n{};return number(value,n)?checked(Kind::Number,n==0?0.0:n):std::nullopt;
        }
        if(token.kind!=K::Dimension&&token.kind!=K::Percentage)return {};
        ++i;
        if(token.kind==K::Dimension) {
          if(auto angle=angleRadians(token.text))return checked(Kind::Angle,*angle);
          if(auto dimensional=timeOrResolution(token.text))return dimensional;
        }
        auto length=parseLength(token.text);if(!length)return {};
        if(length->value==0)length->value=0.0; // authored -0 is unsigned CSS zero
        if(length->unit==LengthUnit::Percent)return checked(Kind::Percentage,length->value);
        auto pixels=resolveLengthDouble(*length,context);
        return pixels?checked(Kind::Length,*pixels):std::nullopt;
      }
      std::optional<V> product(unsigned depth) {
        auto a=atom(depth);if(!a)return {};
        while(op("*")||op("/")) {
          const bool divide=op("/");++i;
          auto b=atom(depth);if(!b)return {};
          // Preserve pure percentages for ordinary scalar factors. For
          // compound algebra (or a retained scalar), percentages must
          // become actual lengths, even at a definite zero reference.
          const auto op=divide?LengthOp::Divide:LengthOp::Multiply;
          if(b->kind==Kind::Number||(!divide&&a->kind==Kind::Number)) {
            if((a->kind==Kind::Percentage||b->kind==Kind::Percentage)&&
               a->expression.instructions.empty()&&b->expression.instructions.empty()) {
              const auto computed=mathOperation(op,a->value,b->value);
              if(!computed)return {};
              // A nonfinite percentage can change meaning at a zero
              // reference. Resolve the actual length before folding.
              if(!independentPercentages&&!std::isfinite(*computed)) {
                if(a->kind==Kind::Percentage&&!toLength(*a))return {};
                if(b->kind==Kind::Percentage&&!toLength(*b))return {};
              }
            }
            if(!a->expression.instructions.empty()&&b->kind==Kind::Percentage&&!toLength(*b))return {};
            if(!b->expression.instructions.empty()&&a->kind==Kind::Percentage&&!toLength(*a))return {};
            const auto& dimensional=a->kind==Kind::Number&&!divide?*b:*a;
            const auto kind=dimensional.kind;const auto powers=dimensional.powers;
            a=binary(std::move(*a),std::move(*b),kind,op,powers);
          } else {
            if(!independentPercentages&&a->kind==Kind::Percentage&&!toLength(*a))return {};
            if(!independentPercentages&&b->kind==Kind::Percentage&&!toLength(*b))return {};
            const auto left=dimensionPowers(*a),right=dimensionPowers(*b);
            const int sign=divide?-1:1;
            const DimensionPowers powers{left.length+sign*right.length,left.angle+sign*right.angle,left.percentage+sign*right.percentage,
              left.time+sign*right.time,left.resolution+sign*right.resolution};
            // Each leaf contributes at most one exponent; bound explicitly
            // rather than allow a future parser extension to overflow.
            if(std::abs(powers.length)>1024||std::abs(powers.angle)>1024||std::abs(powers.percentage)>1024||std::abs(powers.time)>1024||std::abs(powers.resolution)>1024)return {};
            a=binary(std::move(*a),std::move(*b),dimensionKind(powers),op,powers);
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
          const auto kind=a->kind;
          a=binary(std::move(*a),std::move(*b),kind,minus?LengthOp::Subtract:LengthOp::Add);
          if(!a)return {};
        }
        return a;
      }
    };
    if(input.empty()||input.front().token.kind!=K::Identifier||!mathFunction(input.front().token.text))return {};
    Parser parser{input,context,retainMixed,options.independentPercentages,options.numbers};
    auto result=parser.atom(0);
    if(!result||result->kind==Kind::Compound||parser.peek().token.kind!=K::End)return {};
    // A percentage is still in percentage points, not logical pixels.
    // Finite percentages keep that representation; infinite percentages
    // must use the property's actual length reference before clamping.
    if(!options.independentPercentages&&range&&result->kind==Kind::Percentage&&std::isinf(result->value))
      if(!parser.toLength(*result))return {};
    if(result->expression.instructions.empty()) {
      if(options.preserveInfinity&&!range&&std::isinf(result->value))return result;
      auto value=normalizedMathResult(result->value,result->kind==Kind::Percentage?std::nullopt:range);
      if(!value)return {};
      result->value=*value;
    }
    return result;
  }

  /// Resolve an ordinary CSS length or length-valued math expression.
  /// Unitless zero is accepted only as an ordinary length, not as calc(0).
  inline std::optional<float> evaluatedLength(std::string_view source,const LengthContext& context={},
      std::optional<MathRange> range={}) {
    std::optional<double> resolved;
    if(auto simple=parseLength(source))resolved=resolveLengthDouble(*simple,context);
    else {
      auto value=evaluateMath(source,context,false,range);
      if(!value||(value->kind!=MathKind::Length&&value->kind!=MathKind::Percentage)||!value->expression.instructions.empty())return {};
      if(value->kind==MathKind::Percentage) {
        if(!context.percentage||!std::isfinite(*context.percentage)||*context.percentage<0)return {};
        value->value=value->value/100.0 * *context.percentage;
      }
      resolved=value->value;
    }
    if(!resolved)return {};
    resolved=normalizedMathResult(*resolved,range);
    if(!resolved||std::abs(*resolved)>std::numeric_limits<float>::max())return {};
    return float(*resolved);
  }
}
