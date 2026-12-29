#pragma once
#include <ladybyte/text.h>
#include <functional>
#include <memory>

#include <cmath>
#include <optional>

namespace ladybyte::ui::detail {
  // Common value boundary for the future native CSS length evaluator.
  // The text service produces measurements; this adapter alone knows
  // the CSS Values & Units fallback rules for missing measurements.
  struct FontMetricReferences {
      std::optional<float> ex,cap,ch,ic;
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
    fontSize=valid(fontSize);
    const auto half=fontSize?std::optional(*fontSize*.5f):std::nullopt;
    auto ex=valid(measured.xHeight);
    auto cap=valid(measured.capHeight);
    auto ch=valid(measured.zeroAdvance,true);
    auto ic=valid(measured.ideographicAdvance,true);
    // Horizontal writing mode: zero is half an em when unavailable,
    // water is one em, x-height half an em, cap-height actual ascent.
    // A real zero advance is not missing. Never manufacture an ascent.
    return {ex?ex:half,cap?cap:valid(measured.ascent),ch?ch:half,ic?ic:fontSize};
  }
}
