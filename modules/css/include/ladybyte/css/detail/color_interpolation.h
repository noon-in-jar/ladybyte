#pragma once
#include <ladybyte/css/detail/color_space_conversion.h>
#include <span>
#include <vector>

namespace ladybyte::css::detail {
  enum class HueInterpolation { Shorter, Longer, Increasing, Decreasing };

  namespace interpolation_detail {
    using Space=FunctionalColorSpace;
    enum class Component { Red, Green, Blue, Lightness, Colorfulness, Hue, OpponentA, OpponentB, White, Black };

    // CSS Color 4 §13.4. Whiteness and blackness are only analogous to
    // themselves; RGB and XYZ components belong to the same categories.
    inline std::array<Component,3> components(Space space) {
      using C=Component;
      switch(space) {
        case Space::Hsl:return {C::Hue,C::Colorfulness,C::Lightness};
        case Space::Hwb:return {C::Hue,C::White,C::Black};
        case Space::Lab:case Space::Oklab:return {C::Lightness,C::OpponentA,C::OpponentB};
        case Space::Lch:case Space::Oklch:return {C::Lightness,C::Colorfulness,C::Hue};
        default:return {C::Red,C::Green,C::Blue};
      }
    }

    inline std::optional<std::size_t> hueIndex(Space space) {
      if(space==Space::Hsl||space==Space::Hwb)return 0;
      if(space==Space::Lch||space==Space::Oklch)return 2;
      return {};
    }

    inline void powerlessHue(FunctionalColor& color) {
      const auto space=color.space;
      if(space==Space::Hwb) {
        if(color.channels[1]&&color.channels[2]) {
          const auto sum=*color.channels[1]+*color.channels[2];
          if(sum>=.99999) {
            color.channels[0].reset();
            if(sum<1.)color.channels[2]=1.-*color.channels[1];
          }
        }
        return;
      }
      const double epsilon=space==Space::Hsl?1e-5:space==Space::Lch?.0015:
        space==Space::Oklch?.000004:0.;
      const auto hue=hueIndex(space);
      if(hue&&color.channels[1]&&*color.channels[1]<=epsilon) {
        color.channels[*hue].reset();
        if(*color.channels[1]>0.)color.channels[1]=0.;
      }
    }

    inline std::array<bool,3> carriedMissing(const FunctionalColor& color,Space target) {
      const auto sourceComponents=components(color.space),targetComponents=components(target);
      std::array<bool,3> carry{},sourceMatched{},targetMatched{};
      for(std::size_t i=0;i<3;++i)for(std::size_t j=0;j<3;++j) {
        if(sourceComponents[i]!=targetComponents[j])continue;
        sourceMatched[i]=targetMatched[j]=true;
        carry[j]=!color.channels[i];
      }
      // The unpaired source/target components form an analogous set.
      // Carry that set only when EVERY unpaired source component is absent.
      bool unmatched=false,allMissing=true;
      for(std::size_t i=0;i<3;++i)if(!sourceMatched[i]) {
        unmatched=true;allMissing=allMissing&&!color.channels[i];
      }
      if(unmatched&&allMissing)for(std::size_t j=0;j<3;++j)
        if(!targetMatched[j])carry[j]=true;
      return carry;
    }

    inline void fillMissing(std::optional<double>& a,std::optional<double>& b) {
      if(!a)a=b;
      else if(!b)b=a;
    }

    inline double hueMix(double a,double b,double t,HueInterpolation mode) {
      a=color_conversion::normalizedHue(a);b=color_conversion::normalizedHue(b);
      const auto delta=b-a;
      switch(mode) {
        case HueInterpolation::Shorter:if(delta>180.)a+=360.;else if(delta< -180.)b+=360.;break;
        case HueInterpolation::Longer:if(delta>=0.&&delta<180.)a+=360.;else if(delta<0.&&delta> -180.)b+=360.;break;
        case HueInterpolation::Increasing:if(b<a)b+=360.;break;
        case HueInterpolation::Decreasing:if(a<b)a+=360.;break;
      }
      return color_conversion::normalizedHue(std::lerp(a,b,t));
    }

    inline double premultiply(double value,std::optional<double> alpha) {
      if(!alpha)return value;
      return *alpha==0.?0.:value * *alpha;
    }
  }

  inline FunctionalColor interpolationColor(const FunctionalColor& source,FunctionalColorSpace target) {
    if(source.space==target)return source;
    const auto carry=interpolation_detail::carriedMissing(source,target);
    auto result=convertColorSpace(source,target);
    interpolation_detail::powerlessHue(result);
    for(std::size_t i=0;i<3;++i)if(carry[i])result.channels[i].reset();
    return result;
  }

  // Color 4 §13. Missing values borrow the other endpoint's component
  // before alpha premultiplication. Hue is never premultiplied.
  inline FunctionalColor interpolateColor(const FunctionalColor& first,const FunctionalColor& second,
      FunctionalColorSpace space,double progress,HueInterpolation hueMode=HueInterpolation::Shorter) {
    using namespace interpolation_detail;
    auto a=interpolationColor(first,space),b=interpolationColor(second,space);
    fillMissing(a.alpha,b.alpha);
    FunctionalColor result{space,{},std::nullopt,false,true};
    if(a.alpha&&b.alpha)result.alpha=std::lerp(*a.alpha,*b.alpha,progress);
    const auto hue=hueIndex(space);
    for(std::size_t i=0;i<3;++i) {
      fillMissing(a.channels[i],b.channels[i]);
      if(!a.channels[i]||!b.channels[i])continue;
      if(hue&&*hue==i)result.channels[i]=hueMix(*a.channels[i],*b.channels[i],progress,hueMode);
      else {
        const auto mixed=std::lerp(premultiply(*a.channels[i],a.alpha),
                                  premultiply(*b.channels[i],b.alpha),progress);
        result.channels[i]=result.alpha&&*result.alpha!=0.?mixed / *result.alpha:mixed;
      }
    }
    return result;
  }

  struct ColorMixItem {
    FunctionalColor color;
    std::optional<double> weight; // fraction, not a percent-number
  };

  // CSS Color 5 §3 and CSS Values 5 §6.1. The ordered reduction also
  // supports variadic mixes, for which polar hue adjustment depends on
  // the previous combined item. Missing/zero alpha stays representable.
  inline std::optional<FunctionalColor> mixColorValues(std::span<const ColorMixItem> items,
      FunctionalColorSpace space,HueInterpolation hueMode=HueInterpolation::Shorter) {
    if(items.empty())return {};
    double specified=0.;std::size_t omitted=0;
    for(const auto& item:items) {
      if(!item.weight)++omitted;
      else {
        const auto weight=*item.weight;
        if(!std::isfinite(weight)||weight<0.||weight>1.)return {};
        specified+=weight;
      }
    }
    const double share=omitted?(1.-std::min(specified,1.))/static_cast<double>(omitted):0.;
    const double total=specified+share*static_cast<double>(omitted);
    // Normalize only proportions: multiplying each by the same factor
    // cancels out in every pairwise progress quotient.
    double weight=items.front().weight.value_or(share);
    auto result=items.front().color;
    if(items.size()==1)result=interpolationColor(result,space);
    else for(std::size_t i=1;i<items.size();++i) {
      const double next=items[i].weight.value_or(share),combined=weight+next;
      result=interpolateColor(result,items[i].color,space,combined>0.?next/combined:.5,hueMode);
      weight=combined;
    }
    if(result.alpha)*result.alpha*=std::min(total,1.);
    return result;
  }
}
