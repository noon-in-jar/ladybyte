#include <ladybyte/css/media.h>
#include <ladybyte/css/ast.h>
#include <ladybyte/css/lexer.h>
#include <ladybyte/css/variables.h>
#include <ladybyte/css/detail/math.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <set>
#include <limits>
#include <span>
#include <string>
#include <vector>

namespace ladybyte::css {
  namespace {
    using K=TokenKind;using T=MediaTruth;using Q=std::optional<T>;
    using Tokens=std::span<const Token>;
    enum class Feature { Width, Height, AspectRatio, Orientation, Resolution, Color, Monochrome, ColorIndex, ColorGamut, DynamicRange, VideoColorGamut, VideoDynamicRange, DisplayMode, Update, OverflowBlock, OverflowInline, InvertedColors, EnvironmentBlending, NavControls, Scripting, HorizontalViewportSegments, VerticalViewportSegments, Grid, Scan, ColorScheme, ReducedMotion, Contrast, ReducedTransparency, ReducedData, ForcedColors, Pointer, Hover, AnyPointer, AnyHover };
    enum class Compare { Eq, Lt, Le, Gt, Ge };
    T truth(bool b){return b?T::True:T::False;}
    T negate(T a){return a==T::Unknown?a:truth(a==T::False);}
    T conjunction(T a,T b){
      if(a==T::False||b==T::False)return T::False;
      return a==T::Unknown||b==T::Unknown?T::Unknown:T::True;
    }
    T disjunction(T a,T b){
      if(a==T::True||b==T::True)return T::True;
      return a==T::Unknown||b==T::Unknown?T::Unknown:T::False;
    }
    std::optional<std::string> ident(Tokens s){
      if(s.size()!=1||s.front().kind!=K::Identifier)return {};
      auto name=identifierName(s.front().text);
      if(name)for(auto& c:*name)if(c>='A'&&c<='Z')c=char(c-'A'+'a');
      return name;
    }
    std::optional<std::string> extensionName(Tokens s) {
      if(s.size()!=1||s.front().kind!=K::Identifier)return {};
      auto name=identifierName(s.front().text);
      // MQ5 uses <extension-name>, including the bare -- identifier
      // (unlike the custom-property grammar).
      if(!name||!name->starts_with("--"))return {};
      return name;
    }
    bool keyword(const Token& t,std::string_view name){return ident(Tokens(&t,1))==name;}
    bool punct(const Token& t,std::string_view text){return t.kind==K::Delimiter&&t.text==text;}
    bool adjacent(const Token& a,const Token& b){return a.range.end.offset==b.range.begin.offset;}
    std::optional<Feature> feature(std::string_view s){
      if(s=="width")return Feature::Width;
      if(s=="height")return Feature::Height;
      if(s=="aspect-ratio")return Feature::AspectRatio;
      if(s=="orientation")return Feature::Orientation;
      if(s=="resolution")return Feature::Resolution;
      if(s=="color")return Feature::Color;
      if(s=="monochrome")return Feature::Monochrome;
      if(s=="color-index")return Feature::ColorIndex;
      if(s=="color-gamut")return Feature::ColorGamut;
      if(s=="dynamic-range")return Feature::DynamicRange;
      if(s=="video-color-gamut")return Feature::VideoColorGamut;
      if(s=="video-dynamic-range")return Feature::VideoDynamicRange;
      if(s=="display-mode")return Feature::DisplayMode;
      if(s=="update")return Feature::Update;
      if(s=="overflow-block")return Feature::OverflowBlock;
      if(s=="overflow-inline")return Feature::OverflowInline;
      if(s=="inverted-colors")return Feature::InvertedColors;
      if(s=="environment-blending")return Feature::EnvironmentBlending;
      if(s=="nav-controls")return Feature::NavControls;
      if(s=="scripting")return Feature::Scripting;
      if(s=="horizontal-viewport-segments")return Feature::HorizontalViewportSegments;
      if(s=="vertical-viewport-segments")return Feature::VerticalViewportSegments;
      if(s=="grid")return Feature::Grid;
      if(s=="scan")return Feature::Scan;
      if(s=="prefers-color-scheme")return Feature::ColorScheme;
      if(s=="prefers-reduced-motion")return Feature::ReducedMotion;
      if(s=="prefers-contrast")return Feature::Contrast;
      if(s=="prefers-reduced-transparency")return Feature::ReducedTransparency;
      if(s=="prefers-reduced-data")return Feature::ReducedData;
      if(s=="forced-colors")return Feature::ForcedColors;
      if(s=="pointer")return Feature::Pointer;
      if(s=="hover")return Feature::Hover;
      if(s=="any-pointer")return Feature::AnyPointer;
      if(s=="any-hover")return Feature::AnyHover;
      return {};
    }
    bool integerFeature(Feature f) {
      return f==Feature::Color||f==Feature::Monochrome||f==Feature::ColorIndex||
        f==Feature::HorizontalViewportSegments||f==Feature::VerticalViewportSegments;
    }
    bool rangeFeature(Feature f){
      return f==Feature::Width||f==Feature::Height||f==Feature::AspectRatio||f==Feature::Resolution||integerFeature(f);
    }
    Compare reverse(Compare c){
      switch(c){case Compare::Lt:return Compare::Gt;case Compare::Le:return Compare::Ge;
        case Compare::Gt:return Compare::Lt;case Compare::Ge:return Compare::Le;default:return c;}
    }
    bool compare(long double a,Compare op,long double b){
      switch(op){case Compare::Eq:return a==b;case Compare::Lt:return a<b;case Compare::Le:return a<=b;
        case Compare::Gt:return a>b;case Compare::Ge:return a>=b;}return false;
    }
    bool finiteSize(MediaSize s){
      return std::isfinite(s.width)&&std::isfinite(s.height)&&s.width>=0&&s.height>=0;
    }
    struct Operator {std::size_t first,last;Compare op;};
    struct Ratio {double numerator,denominator;};
    // Compare positive products without depending on the target's long
    // double ABI (Apple arm64/MSVC and Linux x86 differ). Scaling mantissas
    // avoids overflow/underflow; FMA recovers the rounding residual.
    struct Product {
      double high{},low{};
      int exponent{};
    };
    Product product(double a,double b){
      if(a==0||b==0)return {};
      int ea{},eb{};
      auto ma=std::frexp(a,&ea),mb=std::frexp(b,&eb);
      auto high=ma*mb,low=std::fma(ma,mb,-high);int exponent=ea+eb;
      if(high<.5||(high==.5&&low<0)){high*=2;low*=2;--exponent;}
      return {high,low,exponent};
    }
    int compareProducts(Product a,Product b){
      if(a.high==0||b.high==0)return (a.high>0)-(b.high>0);
      if(a.exponent!=b.exponent)return (a.exponent>b.exponent)-(a.exponent<b.exponent);
      if(a.high!=b.high)return (a.high>b.high)-(a.high<b.high);
      return (a.low>b.low)-(a.low<b.low);
    }
    bool compareRatio(Ratio a,Compare op,Ratio b,bool literal){
      if(literal||a.denominator==0||b.denominator==0){
        auto value=[](Ratio r){return r.denominator==0?std::numeric_limits<double>::infinity():r.numerator/r.denominator;};
        return literal?compare(float(value(a)),op,float(value(b))):compare(value(a),op,value(b));
      }
      return compare(compareProducts(product(a.numerator,b.denominator),
        product(b.numerator,a.denominator)),op,0);
    }

    // Balanced block handling also bounds the general-enclosed grammar.
    bool opens(K k){return k==K::OpenParen||k==K::OpenBracket||k==K::OpenBrace;}
    bool closes(K k){return k==K::CloseParen||k==K::CloseBracket||k==K::CloseBrace;}
    K closeFor(K k){
      if(k==K::OpenParen)return K::CloseParen;
      if(k==K::OpenBracket)return K::CloseBracket;
      return K::CloseBrace;
    }
    std::optional<std::size_t> blockEnd(Tokens t,std::size_t start){
      if(start>=t.size()||!opens(t[start].kind))return {};
      std::vector<K> pending{closeFor(t[start].kind)};
      for(std::size_t i=start+1;i<t.size();++i){
        auto k=t[i].kind;
        if(opens(k)){if(pending.size()>=64)return {};pending.push_back(closeFor(k));}
        else if(closes(k)){
          if(pending.empty()||pending.back()!=k)return {};
          pending.pop_back();if(pending.empty())return i;
        }
      }
      return {};
    }

    using AliasLookup=std::function<T(std::string_view)>;
    struct Evaluator {
      std::string_view source;
      const MediaEnvironment& env;
      const AliasLookup* aliases{};
      std::vector<std::string>* aliasReferences{};

      detail::LengthContext lengths()const{
        auto variants=env.viewportVariants.value_or(MediaViewportVariants{
          env.viewport,env.viewport,env.viewport});
        detail::LengthContext ctx;
        if(std::isfinite(env.initialFontSize)&&env.initialFontSize>=0)ctx.em=ctx.rem=env.initialFontSize;
        if(variants.large&&finiteSize(*variants.large)){ctx.viewportWidth=variants.large->width;ctx.viewportHeight=variants.large->height;}
        if(variants.small&&finiteSize(*variants.small)){ctx.smallViewportWidth=variants.small->width;ctx.smallViewportHeight=variants.small->height;}
        if(variants.dynamic&&finiteSize(*variants.dynamic)){ctx.dynamicViewportWidth=variants.dynamic->width;ctx.dynamicViewportHeight=variants.dynamic->height;}
        if(env.initialLineHeight&&std::isfinite(*env.initialLineHeight)&&*env.initialLineHeight>=0)
          ctx.lineHeight=ctx.rootLineHeight=env.initialLineHeight;
        return ctx;
      }
      std::string_view text(Tokens s)const{
        if(s.empty())return {};
        auto a=s.front().range.begin.offset,b=s.back().range.end.offset;
        return source.substr(a,b-a);
      }
      std::optional<long double> length(Tokens t)const{
        auto ctx=lengths();
        if(auto l=detail::parseLength(text(t))){
          if(l->unit==detail::LengthUnit::Percent)return {};
          if(auto v=detail::resolveLengthDouble(*l,ctx))return *v;
          return {};
        }
        auto v=detail::evaluateMath(text(t),ctx,false,{}, {.preserveInfinity=true});
        if(!v||v->kind!=detail::MathKind::Length||!v->expression.instructions.empty())return {};
        return v->value;
      }
      std::optional<long double> number(Tokens t)const{
        if(t.size()==1&&t.front().kind==K::Number){
          auto simple=t.front().text;if(simple.starts_with('+'))simple.remove_prefix(1);
          double value{};if(detail::number(simple,value))return value;return {};
        }
        auto v=detail::evaluateMath(text(t),lengths(),false,{}, {.preserveInfinity=true});
        if(!v||v->kind!=detail::MathKind::Number||!v->expression.instructions.empty())return {};
        return v->value;
      }
      // CSS <integer> literals are syntactically integral (not 8.0 or
      // 8e0). Math-valued integers round nearest, ties toward +infinity.
      // Bound the representable CSS integer range before conversion.
      static constexpr long double minInteger=std::numeric_limits<std::int32_t>::min();
      static constexpr long double maxInteger=std::numeric_limits<std::int32_t>::max();
      std::optional<long double> integer(Tokens t)const {
        if(t.size()==1&&t.front().kind==K::Number) {
          auto raw=t.front().text;
          const bool negative=raw.starts_with('-');
          if(negative||raw.starts_with('+'))raw.remove_prefix(1);
          if(raw.empty())return {};
          const auto bound=negative?-minInteger:maxInteger;
          long double magnitude=0;
          for(char c:raw) {
            if(c<'0'||c>'9')return {};
            magnitude=std::min(bound,magnitude*10+(c-'0'));
          }
          return negative?-magnitude:magnitude;
        }
        auto value=number(t);
        if(!value)return {};
        if(std::isnan(*value))return 0;
        return std::floor(std::clamp(*value,minInteger,maxInteger)+.5L);
      }
      static std::optional<long double> outputInteger(std::optional<std::uint32_t> value) {
        if(!value)return {};
        return std::min(static_cast<long double>(*value),maxInteger);
      }
      std::optional<Ratio> ratio(Tokens t)const{
        std::optional<std::size_t> slash;
        for(std::size_t i=0;i<t.size();++i){
          if(opens(t[i].kind)){auto end=blockEnd(t,i);if(!end)return {};i=*end;}
          else if(punct(t[i],"/")){if(slash)return {};slash=i;}
        }
        auto a=number(slash?t.first(*slash):t);
        auto b=slash?number(t.subspan(*slash+1)):std::optional<long double>{1};
        if(!a||!b||*a<0||std::isnan(*a)||std::isnan(*b))return {};
        if(*b<0){
          // A calculated denominator is clamped to its nonnegative
          // ratio range. A negative literal is an invalid feature value.
          auto denominator=t.subspan(*slash+1);
          if(denominator.size()==1&&denominator.front().kind==K::Number)return {};
          *b=0;
        }
        if(*b==0)return Ratio{1,0};
        if(std::isinf(*a)&&std::isinf(*b))return {};
        if(std::isinf(*a))return Ratio{1,0};
        if(std::isinf(*b))return Ratio{0,1};
        return Ratio{double(*a),double(*b)};
      }
      std::optional<long double> resolution(Tokens t)const{
        if(t.size()==1&&t.front().kind==K::Dimension){
          auto v=detail::timeOrResolution(t.front().text);
          if(v&&v->kind==detail::MathKind::Resolution&&v->value>=0)return v->value;
          return {};
        }
        auto v=detail::evaluateMath(text(t),lengths(),false,{}, {.preserveInfinity=true});
        if(!v||v->kind!=detail::MathKind::Resolution||!v->expression.instructions.empty())return {};
        return v->value;
      }
      std::optional<long double> actual(Feature f)const{
        switch(f){
          case Feature::Width:if(finiteSize(env.viewport))return env.viewport.width;break;
          case Feature::Height:if(finiteSize(env.viewport))return env.viewport.height;break;
          case Feature::AspectRatio:
            if(finiteSize(env.viewport)){
              if(env.viewport.height==0)return std::numeric_limits<long double>::infinity();
              return static_cast<long double>(env.viewport.width)/env.viewport.height;
            }break;
          case Feature::Resolution:if(env.resolutionDppx&&std::isfinite(*env.resolutionDppx)&&*env.resolutionDppx>=0)return *env.resolutionDppx;break;
          case Feature::Color:return outputInteger(env.output.colorBits);
          case Feature::Monochrome:return outputInteger(env.output.monochromeBits);
          case Feature::ColorIndex:return outputInteger(env.output.colorIndexEntries);
          case Feature::HorizontalViewportSegments:
            if(env.segments.horizontal.value_or(0)>0)return outputInteger(env.segments.horizontal);break;
          case Feature::VerticalViewportSegments:
            if(env.segments.vertical.value_or(0)>0)return outputInteger(env.segments.vertical);break;
          default:break;
        }
        return {};
      }
      T range(Feature f,Compare op,Tokens value)const{
        if(!rangeFeature(f))return T::Unknown;
        if(f==Feature::AspectRatio){
          if(!finiteSize(env.viewport))return T::Unknown;
          auto b=ratio(value);if(!b)return T::Unknown;
          const bool literal=std::ranges::all_of(value,[](const Token& token){
            return token.kind==K::Number||punct(token,"/");
          });
          return truth(compareRatio({env.viewport.width,env.viewport.height},op,*b,literal));
        }
        auto a=actual(f);
        auto b=integerFeature(f)?integer(value):f==Feature::Resolution?resolution(value):length(value);
        return a&&b?truth(compare(*a,op,*b)):T::Unknown;
      }
      static T known(std::optional<bool> value){return value?truth(*value):T::Unknown;}

      // Each cumulative threshold has positive evidence at or above it
      // and negative evidence at or below it. Inconsistent observations
      // do not prove either claim (including under negation).
      static T orderedCapability(std::span<const std::optional<bool>> facts,std::size_t threshold) {
        bool yes=false,no=false;
        for(std::size_t i=0;i<facts.size();++i) {
          yes|=i>=threshold&&facts[i]==true;
          no|=i<=threshold&&facts[i]==false;
        }
        return yes==no?T::Unknown:truth(yes);
      }
      static T colorGamut(const MediaColorCapabilities& facts,std::size_t threshold) {
        const std::optional<bool> values[]{facts.srgb,facts.p3,facts.rec2020};
        return orderedCapability(values,threshold);
      }
      static T dynamicRange(const MediaColorCapabilities& facts,std::size_t threshold) {
        const std::optional<bool> values[]{facts.standardRange,facts.highRange};
        return orderedCapability(values,threshold);
      }
      T effectiveColorGamut(std::size_t threshold)const{
        return conjunction(colorGamut(env.rendererColor,threshold),colorGamut(env.output.visual,threshold));
      }
      T effectiveDynamicRange(std::size_t threshold)const{
        return conjunction(dynamicRange(env.rendererColor,threshold),dynamicRange(env.output.visual,threshold));
      }

      T videoColorGamut(std::size_t threshold)const{
        switch(env.video.plane) {
          case MediaVideoPlane::Shared:return effectiveColorGamut(threshold);
          case MediaVideoPlane::Independent:return conjunction(colorGamut(env.video.renderer,threshold),colorGamut(env.video.output,threshold));
          default:return T::Unknown;
        }
      }
      T videoDynamicRange(std::size_t threshold)const{
        switch(env.video.plane) {
          case MediaVideoPlane::Shared:return effectiveDynamicRange(threshold);
          case MediaVideoPlane::Independent:return conjunction(dynamicRange(env.video.renderer,threshold),dynamicRange(env.video.output,threshold));
          default:return T::Unknown;
        }
      }

      T reportedAnyPrecision(MediaPointer pointer)const{
        const auto& input=env.input;
        // A confirmed primary pointing device is necessarily available.
        if(input.primaryPointer==pointer)return T::True;
        return known(pointer==MediaPointer::Fine?input.anyFine:input.anyCoarse);
      }
      T anyPointerPresence()const{
        // Hover requires a pointing device, even when its precision is
        // not yet known. Only a confirmed empty union is false.
        if(env.input.primaryPointer&&*env.input.primaryPointer!=MediaPointer::None)return T::True;
        if(env.input.primaryHover==true||env.input.anyHover==true)return T::True;
        return disjunction(reportedAnyPrecision(MediaPointer::Coarse),reportedAnyPrecision(MediaPointer::Fine));
      }
      T anyPointerPrecision(MediaPointer pointer)const{
        auto value=reportedAnyPrecision(pointer);
        if(value!=T::Unknown)return value;
        const auto other=pointer==MediaPointer::Fine?MediaPointer::Coarse:MediaPointer::Fine;
        // A proven nonempty union with one precision ruled out implies
        // the other precision, even if its direct report is missing.
        if(anyPointerPresence()==T::True&&reportedAnyPrecision(other)==T::False)return T::True;
        return T::Unknown;
      }
      T primaryPointerPresence()const{
        if(env.input.primaryPointer)return truth(*env.input.primaryPointer!=MediaPointer::None);
        if(env.input.primaryHover==true)return T::True;
        if(anyPointerPresence()==T::False)return T::False;
        return T::Unknown;
      }
      T pointerValue(MediaPointer pointer)const{
        if(env.input.primaryPointer)return truth(*env.input.primaryPointer==pointer);
        auto present=primaryPointerPresence();
        if(pointer==MediaPointer::None)return negate(present);
        if(present==T::False||anyPointerPrecision(pointer)==T::False)return T::False;
        // Presence alone cannot establish primary precision. But if it
        // is known to point and one of the two precisions is impossible,
        // the remaining precision is logically determined.
        const auto other=pointer==MediaPointer::Fine?MediaPointer::Coarse:MediaPointer::Fine;
        if(present==T::True&&anyPointerPrecision(other)==T::False)return T::True;
        return T::Unknown;
      }
      T anyHoverValue()const{
        if(env.input.primaryHover==true||env.input.anyHover==true)return T::True;
        if(env.input.anyHover==false||anyPointerPresence()==T::False)return T::False;
        return T::Unknown;
      }
      T primaryHoverValue()const{
        if(env.input.primaryPointer==MediaPointer::None)return T::False;
        if(env.input.primaryHover)return truth(*env.input.primaryHover);
        if(anyHoverValue()==T::False)return T::False;
        return T::Unknown;
      }

      std::optional<MediaContrast> effectiveContrast()const {
        if(!env.forcedColors.active)return env.accessibility.contrast;
        const auto contrast=env.forcedColors.paletteContrast.value_or(MediaContrast::Custom);
        return contrast==MediaContrast::NoPreference?MediaContrast::Custom:contrast;
      }
      std::optional<MediaScan> effectiveScan()const {
        // A verified embedding host may override the automatic output
        // observation. Clearing that override returns to actual evidence.
        return env.displayCharacteristics.scan?env.displayCharacteristics.scan:env.output.scan;
      }
      T boolean(Feature f)const{
        if(rangeFeature(f)){auto v=actual(f);return v?truth(*v!=0):T::Unknown;}
        if(f==Feature::Orientation)return finiteSize(env.viewport)?T::True:T::Unknown;
        if(f==Feature::ColorGamut)return effectiveColorGamut(0);
        if(f==Feature::DynamicRange)return effectiveDynamicRange(0);
        if(f==Feature::VideoColorGamut)return videoColorGamut(0);
        if(f==Feature::VideoDynamicRange)return videoDynamicRange(0);
        if(f==Feature::DisplayMode)return env.displayMode?T::True:T::Unknown;
        if(f==Feature::Update)return env.update?truth(*env.update!=MediaUpdate::None):T::Unknown;
        if(f==Feature::OverflowBlock)return env.overflow.block?truth(*env.overflow.block!=MediaOverflowBlock::None):T::Unknown;
        if(f==Feature::OverflowInline)return env.overflow.inlineAxis?truth(*env.overflow.inlineAxis!=MediaOverflowInline::None):T::Unknown;
        if(f==Feature::InvertedColors)return known(env.invertedColors);
        if(f==Feature::EnvironmentBlending)return env.environmentBlending?T::True:T::Unknown;
        if(f==Feature::NavControls)return env.navControls?truth(*env.navControls!=MediaNavControls::None):T::Unknown;
        if(f==Feature::Scripting)return env.scripting?truth(*env.scripting!=MediaScripting::None):T::Unknown;
        if(f==Feature::Grid)return known(env.displayCharacteristics.grid);
        if(f==Feature::Scan){auto scan=effectiveScan();return scan?truth(*scan!=MediaScan::NotApplicable):T::Unknown;}
        if(f==Feature::ColorScheme)return env.preferredDark?T::True:T::Unknown;
        if(f==Feature::ReducedMotion)return known(env.reducedMotion);
        if(f==Feature::Contrast){auto contrast=effectiveContrast();return contrast?
          truth(*contrast!=MediaContrast::NoPreference):T::Unknown;}
        if(f==Feature::ReducedTransparency)return known(env.accessibility.reducedTransparency);
        if(f==Feature::ReducedData)return known(env.reducedData);
        if(f==Feature::ForcedColors)return truth(env.forcedColors.active);
        if(f==Feature::Pointer)return primaryPointerPresence();
        if(f==Feature::AnyPointer)return anyPointerPresence();
        if(f==Feature::Hover)return primaryHoverValue();
        if(f==Feature::AnyHover)return anyHoverValue();
        return T::Unknown;
      }
      T discrete(Feature f,Tokens value)const{
        // <mq-boolean> is an integer restricted to 0 or 1, not a
        // numeric range feature. Reuse the CSS integer math grammar.
        if(f==Feature::Grid) {
          auto v=integer(value);
          if(!v||(*v!=0&&*v!=1)||!env.displayCharacteristics.grid)return T::Unknown;
          return truth((*v==1)==*env.displayCharacteristics.grid);
        }
        auto word=ident(value);if(!word)return T::Unknown;
        if(f==Feature::Scan){
          if(*word!="interlace"&&*word!="progressive")return T::Unknown;
          auto scan=effectiveScan();if(!scan)return T::Unknown;
          return truth(*scan==(*word=="interlace"?MediaScan::Interlace:MediaScan::Progressive));
        }
        if(f==Feature::Orientation&&finiteSize(env.viewport)){
          if(*word!="portrait"&&*word!="landscape")return T::Unknown;
          return truth((*word=="portrait")==(env.viewport.height>=env.viewport.width));
        }
        if(f==Feature::ColorGamut||f==Feature::VideoColorGamut){
          auto evaluate=[&](std::size_t threshold){return f==Feature::VideoColorGamut?videoColorGamut(threshold):effectiveColorGamut(threshold);};
          if(*word=="srgb")return evaluate(0);
          if(*word=="p3")return evaluate(1);
          if(*word=="rec2020")return evaluate(2);
          return T::Unknown;
        }
        if(f==Feature::DynamicRange||f==Feature::VideoDynamicRange){
          auto evaluate=[&](std::size_t threshold){return f==Feature::VideoDynamicRange?videoDynamicRange(threshold):effectiveDynamicRange(threshold);};
          if(*word=="standard")return evaluate(0);
          if(*word=="high")return evaluate(1);
          return T::Unknown;
        }
        if(f==Feature::DisplayMode){
          using D=MediaDisplayMode;
          std::optional<D> mode;
          if(*word=="fullscreen")mode=D::Fullscreen;
          else if(*word=="standalone")mode=D::Standalone;
          else if(*word=="minimal-ui")mode=D::MinimalUi;
          else if(*word=="browser")mode=D::Browser;
          else if(*word=="picture-in-picture")mode=D::PictureInPicture;
          else if(*word=="window-controls-overlay")mode=D::WindowControlsOverlay;
          else if(*word=="tabbed")mode=D::Tabbed;
          else if(*word=="unframed")mode=D::Unframed;
          if(!mode||!env.displayMode)return T::Unknown;
          return truth(*mode==*env.displayMode);
        }
        if(f==Feature::Update){
          using U=MediaUpdate;
          std::optional<U> capability;
          if(*word=="none")capability=U::None;
          else if(*word=="slow")capability=U::Slow;
          else if(*word=="fast")capability=U::Fast;
          if(!capability||!env.update)return T::Unknown;
          return truth(*capability==*env.update);
        }
        if(f==Feature::OverflowBlock){
          using O=MediaOverflowBlock;
          std::optional<O> mode;
          if(*word=="none")mode=O::None;
          else if(*word=="scroll")mode=O::Scroll;
          else if(*word=="paged")mode=O::Paged;
          if(!mode||!env.overflow.block)return T::Unknown;
          return truth(*mode==*env.overflow.block);
        }
        if(f==Feature::OverflowInline){
          using O=MediaOverflowInline;
          std::optional<O> mode;
          if(*word=="none")mode=O::None;
          else if(*word=="scroll")mode=O::Scroll;
          if(!mode||!env.overflow.inlineAxis)return T::Unknown;
          return truth(*mode==*env.overflow.inlineAxis);
        }
        if(f==Feature::InvertedColors){
          if(*word!="none"&&*word!="inverted")return T::Unknown;
          return env.invertedColors?truth(*env.invertedColors==(*word=="inverted")):T::Unknown;
        }
        if(f==Feature::EnvironmentBlending){
          using B=MediaEnvironmentBlending;
          std::optional<B> mode;
          if(*word=="opaque")mode=B::Opaque;
          else if(*word=="additive")mode=B::Additive;
          else if(*word=="subtractive")mode=B::Subtractive;
          if(!mode||!env.environmentBlending)return T::Unknown;
          return truth(*mode==*env.environmentBlending);
        }
        if(f==Feature::NavControls){
          if(*word!="none"&&*word!="back")return T::Unknown;
          return env.navControls?truth(*env.navControls==(*word=="back"?MediaNavControls::Back:MediaNavControls::None)):T::Unknown;
        }
        if(f==Feature::Scripting){
          using S=MediaScripting;
          std::optional<S> mode;
          if(*word=="none")mode=S::None;
          else if(*word=="initial-only")mode=S::InitialOnly;
          else if(*word=="enabled")mode=S::Enabled;
          if(!mode||!env.scripting)return T::Unknown;
          return truth(*mode==*env.scripting);
        }
        if(f==Feature::ColorScheme&&env.preferredDark){
          if(*word!="light"&&*word!="dark")return T::Unknown;
          return truth((*word=="dark")==*env.preferredDark);
        }
        if(f==Feature::ReducedMotion&&env.reducedMotion){
          if(*word!="reduce"&&*word!="no-preference")return T::Unknown;
          return truth((*word=="reduce")==*env.reducedMotion);
        }
        if(f==Feature::Contrast){
          std::optional<MediaContrast> contrast;
          if(*word=="no-preference")contrast=MediaContrast::NoPreference;
          else if(*word=="more")contrast=MediaContrast::More;
          else if(*word=="less")contrast=MediaContrast::Less;
          else if(*word=="custom")contrast=MediaContrast::Custom;
          const auto actual=effectiveContrast();
          if(!contrast||!actual)return T::Unknown;
          return truth(*contrast==*actual);
        }
        if(f==Feature::ReducedData){
          if(*word!="reduce"&&*word!="no-preference")return T::Unknown;
          if(!env.reducedData)return T::Unknown;
          return truth((*word=="reduce")==*env.reducedData);
        }
        if(f==Feature::ReducedTransparency){
          if(*word!="reduce"&&*word!="no-preference")return T::Unknown;
          if(!env.accessibility.reducedTransparency)return T::Unknown;
          return truth((*word=="reduce")==*env.accessibility.reducedTransparency);
        }
        if(f==Feature::ForcedColors){
          if(*word!="active"&&*word!="none")return T::Unknown;
          return truth((*word=="active")==env.forcedColors.active);
        }
        if(f==Feature::Pointer||f==Feature::AnyPointer){
          std::optional<MediaPointer> pointer;
          if(*word=="none")pointer=MediaPointer::None;
          else if(*word=="coarse")pointer=MediaPointer::Coarse;
          else if(*word=="fine")pointer=MediaPointer::Fine;
          if(!pointer)return T::Unknown;
          if(f==Feature::Pointer)return pointerValue(*pointer);
          if(*pointer==MediaPointer::None)return negate(anyPointerPresence());
          return anyPointerPrecision(*pointer);
        }
        if(f==Feature::Hover||f==Feature::AnyHover){
          if(*word!="hover"&&*word!="none")return T::Unknown;
          auto value=f==Feature::Hover?primaryHoverValue():anyHoverValue();
          return *word=="hover"?value:negate(value);
        }
        return T::Unknown;
      }

      bool commentAdjacent(const Token& a,const Token& b)const{
        auto gap=source.substr(a.range.end.offset,b.range.begin.offset-a.range.end.offset);
        while(gap.starts_with("/*")){
          auto end=gap.find("*/",2);if(end==gap.npos)return false;
          gap.remove_prefix(end+2);
        }
        return gap.empty();
      }

      // Evaluate a media feature, or unknown general-enclosed content.
      // A malformed recognized value must stay unknown under NOT.
      T mediaFeature(Tokens t)const{
        if(auto name=extensionName(t)) {
          if(aliasReferences)aliasReferences->push_back(*name);
          return aliases?(*aliases)(*name):T::Unknown;
        }
        if(auto word=ident(t)){
          auto f=feature(*word);return f?boolean(*f):T::Unknown;
        }
        if(t.size()>=2&&t[0].kind==K::Identifier&&t[1].kind==K::Colon){
          auto decoded=ident(t.first(1));if(!decoded)return T::Unknown;auto name=*decoded;
          Compare op=Compare::Eq;
          if(name.starts_with("min-")){name.erase(0,4);op=Compare::Ge;}
          else if(name.starts_with("max-")){name.erase(0,4);op=Compare::Le;}
          auto f=feature(name);if(!f)return T::Unknown;
          if(rangeFeature(*f))return range(*f,op,t.subspan(2));
          return op==Compare::Eq?discrete(*f,t.subspan(2)):T::Unknown;
        }
        std::vector<Operator> ops;
        for(std::size_t i=0;i<t.size();++i){
          if(opens(t[i].kind)){auto end=blockEnd(t,i);if(!end)return T::Unknown;i=*end;continue;}
          if(punct(t[i],"=")||punct(t[i],"<")||punct(t[i],">")){
            auto op=punct(t[i],"=")?Compare::Eq:punct(t[i],"<")?Compare::Lt:Compare::Gt;
            std::size_t first=i;
            if(op!=Compare::Eq&&i+1<t.size()&&punct(t[i+1],"=")&&commentAdjacent(t[i],t[i+1])){
              ++i;op=op==Compare::Lt?Compare::Le:Compare::Ge;
            }
            ops.push_back({first,i+1,op});
            if(ops.size()>2)return T::Unknown;
          }
        }
        if(ops.empty())return T::Unknown;
        auto getFeature=[&](Tokens tokens)->std::optional<Feature>{auto word=ident(tokens);return word?feature(*word):std::nullopt;};
        auto left=t.first(ops[0].first);
        if(ops.size()==1){
          auto right=t.subspan(ops[0].last);
          if(auto f=getFeature(left))return range(*f,ops[0].op,right);
          if(auto f=getFeature(right))return range(*f,reverse(ops[0].op),left);
          return T::Unknown;
        }
        auto middle=t.subspan(ops[0].last,ops[1].first-ops[0].last);
        auto right=t.subspan(ops[1].last);
        auto f=getFeature(middle);if(!f)return T::Unknown;
        auto descending=[](Compare c){return c==Compare::Gt||c==Compare::Ge;};
        if(ops[0].op==Compare::Eq||ops[1].op==Compare::Eq||descending(ops[0].op)!=descending(ops[1].op))return T::Unknown;
        return conjunction(range(*f,reverse(ops[0].op),left),range(*f,ops[1].op,right));
      }

      // One media-in-parens. The generic function form is unknown; the
      // parenthesized condition form is recursive and syntax checked.
      Q parens(Tokens t,std::size_t& pos,unsigned depth)const{
        if(depth>32||pos>=t.size())return {};
        if(t[pos].kind==K::Identifier&&pos+1<t.size()&&t[pos+1].kind==K::OpenParen&&adjacent(t[pos],t[pos+1])){
          auto end=blockEnd(t,pos+1);if(!end)return {};
          pos=*end+1;return T::Unknown;
        }
        if(t[pos].kind!=K::OpenParen)return {};
        auto end=blockEnd(t,pos);if(!end)return {};
        auto inner=t.subspan(pos+1,*end-pos-1);pos=*end+1;
        if(inner.empty())return T::Unknown;
        if(inner.front().kind==K::OpenParen||keyword(inner.front(),"not")){
          const auto saved=aliasReferences?aliasReferences->size():0;
          if(auto c=condition(inner,depth+1))return c;
          if(aliasReferences)aliasReferences->resize(saved);
          if(inner.front().kind==K::OpenParen)return {}; // not a general-enclosed identifier
          return T::Unknown;
        }
        // A general-enclosed function can be a nested condition operand.
        if(inner.size()>1&&inner.front().kind==K::Identifier&&inner[1].kind==K::OpenParen&&adjacent(inner.front(),inner[1])){
          const auto saved=aliasReferences?aliasReferences->size():0;
          if(auto c=condition(inner,depth+1))return c;
          if(aliasReferences)aliasReferences->resize(saved);
        }
        return mediaFeature(inner);
      }
      Q condition(Tokens t,unsigned depth,bool allowOr=true)const{
        if(depth>32||t.empty())return {};
        std::size_t pos=0;
        if(keyword(t.front(),"not")){
          ++pos;auto c=parens(t,pos,depth);return c&&pos==t.size()?Q{negate(*c)}:Q{};
        }
        auto value=parens(t,pos,depth);if(!value)return {};
        std::optional<bool> chain;
        while(pos<t.size()){
          auto andWord=keyword(t[pos],"and"),orWord=keyword(t[pos],"or");
          if(!andWord&&(!allowOr||!orWord))return {};
          if(chain&&*chain!=andWord)return {}; // and/or cannot mix without grouping
          chain=andWord;++pos;auto next=parens(t,pos,depth);if(!next)return {};
          value=andWord?conjunction(*value,*next):disjunction(*value,*next);
        }
        return value;
      }
      Q query(Tokens t)const{
        if(t.empty())return {};
        // Non-type queries begin with a parenthesized condition (or a
        // general-enclosed function), optionally preceded by not.
        if(t.front().kind==K::OpenParen||
           (t.size()>1&&t[1].kind==K::OpenParen&&(keyword(t.front(),"not")||adjacent(t.front(),t[1]))))
          return condition(t,0);
        std::size_t pos=0;bool neg=false;
        if(keyword(t.front(),"not")||keyword(t.front(),"only")){
          neg=keyword(t.front(),"not");++pos;
          if(pos<t.size()&&t[pos].kind==K::Identifier&&pos+1<t.size()&&t[pos+1].kind==K::OpenParen&&
             adjacent(t[pos],t[pos+1])&&neg)return condition(t,0);
        }
        if(pos>=t.size())return {};
        auto type=ident(t.subspan(pos,1));++pos;
        if(!type||*type=="not"||*type=="only"||*type=="and"||*type=="or"||*type=="layer")return {};
        T matched=truth(*type=="all"||(*type=="screen"&&env.type==MediaType::Screen)||
          (*type=="print"&&env.type==MediaType::Print));
        if(pos<t.size()){
          if(!keyword(t[pos],"and"))return {};
          auto expr=condition(t.subspan(pos+1),0,false);if(!expr)return {};
          matched=conjunction(matched,*expr);
        }
        return neg?negate(matched):matched;
      }
    };
  }

  namespace {
    std::optional<std::vector<Token>> prepareMediaList(std::string_view source) {
      if(source.size()>65536)return {};
      auto lexed=lex(source);if(!lexed||lexed->size()>4096)return {};
      std::vector<Token> tokens;
      for(const auto& token:*lexed)
        if(token.kind!=K::Whitespace&&token.kind!=K::Comment&&token.kind!=K::End)tokens.push_back(token);
      if(tokens.empty())return tokens; // empty list applies to all media
      // CSS component-value parsing closes unterminated blocks at EOF.
      // Keep malformed mismatched delimiters invalid, and bound recovery.
      std::vector<K> pending;bool balanced=true;
      for(const auto& token:tokens){
        if(opens(token.kind)){
          if(pending.size()>=64)return {};
          pending.push_back(closeFor(token.kind));
        }else if(closes(token.kind)){
          if(pending.empty()||pending.back()!=token.kind){balanced=false;break;}
          pending.pop_back();
        }
      }
      if(balanced){
        const auto end=lexed->back().range.end;
        for(auto it=pending.rbegin();it!=pending.rend();++it){
          const auto k=*it;const auto text=k==K::CloseParen?")":k==K::CloseBracket?"]":"}";
          tokens.push_back({k,text,{end,end}});
        }
      }
      return tokens;
    }

    bool matchMediaList(std::string_view source,const MediaEnvironment& env,const AliasLookup* aliases) {
      auto prepared=prepareMediaList(source);if(!prepared)return false;
      if(prepared->empty())return true;
      const Evaluator evaluator{source,env,aliases};Tokens tokens(*prepared);
      std::size_t start=0;
      for(std::size_t i=0;i<tokens.size();++i) {
        if(opens(tokens[i].kind)){auto end=blockEnd(tokens,i);if(!end)return false;i=*end;continue;}
        if(tokens[i].kind==K::Comma) {
          if(evaluator.query(tokens.subspan(start,i-start))==T::True)return true;
          start=i+1;
        }
      }
      return evaluator.query(tokens.subspan(start))==T::True;
    }

    // Discover references through the same boolean feature grammar,
    // including branches which cannot match the current environment.
    // General-enclosed strings/functions or invalid query members do not
    // contribute dependencies.
    std::vector<std::string> references(std::string_view source) {
      auto prepared=prepareMediaList(source);if(!prepared||prepared->empty())return {};
      MediaEnvironment env{};std::set<std::string> all;
      std::vector<std::string> member;
      const Evaluator evaluator{source,env,nullptr,&member};
      auto add=[&](Tokens query) {
        member.clear();
        if(evaluator.query(query))all.insert(member.begin(),member.end());
      };
      Tokens tokens(*prepared);std::size_t start=0;
      for(std::size_t i=0;i<tokens.size();++i) {
        if(opens(tokens[i].kind)){auto end=blockEnd(tokens,i);if(!end)return {all.begin(),all.end()};i=*end;continue;}
        if(tokens[i].kind==K::Comma){add(tokens.subspan(start,i-start));start=i+1;}
      }
      add(tokens.subspan(start));
      return {all.begin(),all.end()};
    }
  }

  std::optional<CustomMediaDefinition> parseCustomMediaDefinition(std::string_view prelude) {
    if(prelude.size()>65536)return {};
    auto lexed=lex(prelude);if(!lexed||lexed->size()>4096)return {};
    std::vector<Token> tokens;
    for(const auto& token:*lexed)
      if(token.kind!=K::Whitespace&&token.kind!=K::Comment&&token.kind!=K::End)tokens.push_back(token);
    if(tokens.empty())return {};
    auto name=extensionName(Tokens(tokens).first(1));if(!name)return {};
    // An adjacent opening parenthesis belongs to a function token, not a
    // custom-media name. A comment/space separates the tokens.
    if(tokens.size()>1&&tokens[1].kind==K::OpenParen&&adjacent(tokens[0],tokens[1]))return {};
    if(tokens.size()==1)return CustomMediaDefinition{std::move(*name),std::string{}};
    auto rhs=Tokens(tokens).subspan(1);
    if(keyword(rhs.front(),"true")||keyword(rhs.front(),"false")) {
      if(rhs.size()!=1)return {};
      return CustomMediaDefinition{std::move(*name),keyword(rhs.front(),"true")};
    }
    // Keep normal MQ error recovery (invalid list members are nonmatching),
    // but a prelude itself cannot contain another top-level rule.
    for(std::size_t i=0;i<rhs.size();++i) {
      if(opens(rhs[i].kind)){
        if(rhs[i].kind==K::OpenBrace)return {};
        if(auto end=blockEnd(rhs,i)){i=*end;continue;}
        break; // existing MQ parser handles EOF recovery/nonmatching
      }
      if(rhs[i].kind==K::Semicolon||rhs[i].kind==K::AtKeyword||rhs[i].kind==K::CloseBrace)return {};
    }
    const auto offset=rhs.front().range.begin.offset;
    return CustomMediaDefinition{std::move(*name),std::string(prelude.substr(offset))};
  }

  bool CustomMediaRegistry::declare(std::string_view prelude) {
    constexpr std::size_t maxDefinitions=512,maxBytes=2*1024*1024;
    auto definition=parseCustomMediaDefinition(prelude);if(!definition)return false;
    auto existing=definitions_.find(definition->name);
    if(existing==definitions_.end()&&definitions_.size()>=maxDefinitions)return false;
    const auto previous=existing==definitions_.end()?0:existing->second.bytes;
    const auto bytes=prelude.size();
    if(bytes_ - previous + bytes>maxBytes)return false;
    std::vector<std::string> deps;
    if(auto query=std::get_if<std::string>(&definition->query))deps=references(*query);
    auto name=definition->name;
    definitions_.insert_or_assign(std::move(name),Entry{std::move(*definition),std::move(deps),bytes});
    bytes_=bytes_-previous+bytes;
    return true;
  }

  std::size_t CustomMediaRegistry::appendTopLevel(const Stylesheet& sheet) {
    std::size_t count=0;
    for(const auto& node:sheet.rules) {
      if(node.kind!=NodeKind::AtRule||node.hasBlock)continue;
      auto name=identifierName(node.name);if(!name)continue;
      for(auto& c:*name)if(c>='A'&&c<='Z')c=char(c-'A'+'a');
      if(*name=="custom-media"&&declare(node.value))++count;
    }
    return count;
  }

  CustomMediaValues CustomMediaRegistry::resolve(const MediaEnvironment& env)const {
    // Tarjan SCC in dependency order; bounded registry size also bounds
    // recursion. All members of a cycle are undefined, even a member
    // reached via a branch that would otherwise evaluate true.
    struct Visit {std::size_t index,low;bool onStack=true;};
    std::map<std::string,Visit,std::less<>> visited;
    std::vector<std::string> stack;
    CustomMediaValues values;
    std::size_t index=0;
    const AliasLookup resolve=[&](std::string_view name) {
      auto found=values.find(name);
      return found==values.end()?T::Unknown:truth(found->second);
    };
    auto visit=[&](auto&& self,const std::string& name)->void {
      auto [it,_]=visited.emplace(name,Visit{index,index,true});++index;
      auto& state=it->second;stack.push_back(name);
      const auto& entry=definitions_.at(name);
      for(const auto& dependency:entry.references) {
        if(!definitions_.contains(dependency))continue;
        auto seen=visited.find(dependency);
        if(seen==visited.end()) {
          self(self,dependency);
          state.low=std::min(state.low,visited.at(dependency).low);
        } else if(seen->second.onStack)state.low=std::min(state.low,seen->second.index);
      }
      if(state.low!=state.index)return;
      std::vector<std::string> component;
      do {
        component.push_back(std::move(stack.back()));stack.pop_back();
        visited.at(component.back()).onStack=false;
      } while(component.back()!=name);
      if(component.size()!=1||std::ranges::find(entry.references,name)!=entry.references.end())return;
      // Acyclic dependencies already resolved; collapse a defined list
      // to its match boolean (unknown members alone never match it).
      const auto& query=entry.definition.query;
      if(auto value=std::get_if<bool>(&query))values.emplace(name,*value);
      else values.emplace(name,matchMediaList(std::get<std::string>(query),env,&resolve));
    };
    for(const auto& [name,entry]:definitions_)if(!visited.contains(name))visit(visit,name);
    return values;
  }

  bool matchesMediaQuery(std::string_view source,const MediaEnvironment& env) {
    return matchMediaList(source,env,nullptr);
  }
  bool matchesMediaQuery(std::string_view source,const MediaEnvironment& env,const CustomMediaValues& values) {
    const AliasLookup resolve=[&](std::string_view name) {
      auto found=values.find(name);
      return found==values.end()?T::Unknown:truth(found->second);
    };
    return matchMediaList(source,env,&resolve);
  }
}
