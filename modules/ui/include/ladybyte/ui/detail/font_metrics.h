#pragma once
#include <ladybyte/text.h>
#include <functional>
#include <memory>

#include <cmath>
#include <limits>
#include <optional>

namespace ladybyte::ui::detail {
  // Common value boundary for the future native CSS length evaluator.
  // The text service produces measurements; this adapter alone knows
  // the CSS Values & Units fallback rules for missing measurements.
  struct FontMetricReferences {
      std::optional<float> ex,cap,ch,ic,naturalLineHeight;
      bool operator==(const FontMetricReferences&) const = default;
  };
  using FontMetricProvider=std::function<FontMetricReferences()>;
  // One snapshot can be used by multiple longhands and descendants. Only
  // a metric-dependent declaration causes native font resolution.
  inline FontMetricProvider lazyFontMetrics(FontMetricProvider measure) {
    return [measure=std::move(measure),value=std::make_shared<std::optional<FontMetricReferences>>()] {
      if(!*value)*value=measure?measure():FontMetricReferences{};
      return **value;
    };
  }

  inline FontMetricReferences cssFontMetrics(const text::FontMetrics& measured,
      std::optional<float> fontSize) {
    auto valid=[](std::optional<float> value,bool allowZero=false)->std::optional<float> {
      if(!value||!std::isfinite(*value)||*value<0||(!allowZero&&*value==0))return {};
      return value;
    };
    // A real zero-size face has present, zero-valued metrics. It is not
    // a failed lookup and must not fall through to a positive host font.
    if(fontSize && *fontSize==0)return {0.f,0.f,0.f,0.f,0.f};
    fontSize=valid(fontSize);
    const auto half=fontSize?std::optional(*fontSize*.5f):std::nullopt;
    auto ex=valid(measured.xHeight);
    auto cap=valid(measured.capHeight);
    auto ch=valid(measured.zeroAdvance,true);
    auto ic=valid(measured.ideographicAdvance,true);
    // Horizontal writing mode: zero is half an em when unavailable,
    // water is one em, x-height half an em, cap-height actual ascent.
    // A real zero advance is not missing. Never manufacture an ascent.
    return {ex?ex:half,cap?cap:valid(measured.ascent),ch?ch:half,ic?ic:fontSize,valid(measured.naturalLineHeight)};
  }
  using LineMetricProvider=std::function<std::optional<float>()>;
  // A normal line-height is the first available font's theoretical empty
  // line metric. Unitless values retain their own computed multiplier.
  inline std::optional<float> resolveLineHeight(const std::optional<text::LineHeight>& value,
      std::optional<float> fontSize,const FontMetricProvider& metrics) {
    if(!value||value->kind==text::LineHeight::Kind::Normal)
      return metrics?metrics().naturalLineHeight:std::nullopt;
    double resolved=value->value;
    if(value->kind==text::LineHeight::Kind::Factor) {
      if(!fontSize)return {};
      resolved*=*fontSize;
    }
    if(!std::isfinite(resolved)||resolved<0||resolved>std::numeric_limits<float>::max())return {};
    return float(resolved);
  }
  inline LineMetricProvider lazyLineMetric(std::optional<text::LineHeight> value,
      std::optional<float> size,FontMetricProvider metrics) {
    return [value,size,metrics=std::move(metrics)] {return resolveLineHeight(value,size,metrics);};
  }
}
