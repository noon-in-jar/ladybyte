#pragma once
#include <ladybyte/css/detail/property_evaluation.h>
#include <ladybyte/css/detail/property_value.h>
#include <ladybyte/ui/detail/css_values.h>
#include <stdexcept>

namespace ladybyte::ui::detail {
  // The host supplies real per-element references on demand. A provider
  // can enter the same RegisteredPropertyEvaluation transaction when the
  // value itself depends on a computed font property.
  using RegisteredFontSizeProvider=std::function<std::optional<float>()>;
  struct RegisteredCssReferences {
    ViewportUnitReferences viewport;
    RegisteredFontSizeProvider elementFont,rootFont;
    FontMetricProvider elementMetrics,rootMetrics;
    LineMetricProvider elementLine,rootLine;
    css::detail::RegisteredColorContext colors;
  };

  // Do not quietly reinterpret a recognized future typed registration
  // as an unregistered token stream on native. Those grammars need their
  // real resource/transform computed-value model first.
  inline void validateNativeRegistration(const css::Node& node) {
    auto candidate=css::parsePropertyRegistrationCandidate(node);
    if(!candidate)return; // malformed rules are ignored like CSSOM
    using T=css::PropertySyntaxType;
    for(const auto& type:candidate->syntax.alternatives) {
      std::string_view spelling;
      switch(type.type) {
        case T::Image:spelling="<image>";break;
        case T::Url:spelling="<url>";break;
        case T::TransformFunction:spelling="<transform-function>";break;
        case T::TransformList:spelling="<transform-list>";break;
        default:continue;
      }
      throw std::invalid_argument("Registered property "+candidate->name+" uses an unsupported native type "+std::string(spelling));
    }
  }

  inline std::optional<std::string> registeredPrimitiveValue(
      const css::PropertyRegistrationCandidate& property,std::string_view source,bool initial,
      css::detail::PropertyUnitDependencies dependencies,const RegisteredCssReferences& refs) {
    css::detail::LengthContext context{{},{},{},refs.viewport.large.width,refs.viewport.large.height,
      refs.viewport.small.width,refs.viewport.small.height,refs.viewport.dynamic.width,refs.viewport.dynamic.height};
    // Initial values of typed registrations must be independent of
    // element typography; their validator handles that explicitly. A
    // universal token stream must not trigger any typography computation.
    if(!initial&&!property.syntax.universal) {
      dependencies.merge(css::detail::propertyUnitDependencies(source));
      if(dependencies.elementFont) {
        if(!refs.elementFont)return {};
        context.em=refs.elementFont();
        if(!context.em)return {};
      }
      if(dependencies.rootFont) {
        if(!refs.rootFont)return {};
        context.rem=refs.rootFont();
        if(!context.rem)return {};
      }
      if(dependencies.elementMetrics) {
        if(!refs.elementMetrics)return {};
        const auto m=refs.elementMetrics();context.fontMetrics={m.ex,m.cap,m.ch,m.ic};
      }
      if(dependencies.rootMetrics) {
        if(!refs.rootMetrics)return {};
        const auto m=refs.rootMetrics();context.rootFontMetrics={m.ex,m.cap,m.ch,m.ic};
      }
      if(dependencies.elementLine) {
        if(!refs.elementLine)return {};
        context.lineHeight=refs.elementLine();
        if(!context.lineHeight)return {};
      }
      if(dependencies.rootLine) {
        if(!refs.rootLine)return {};
        context.rootLineHeight=refs.rootLine();
        if(!context.rootLineHeight)return {};
      }
      if(dependencies.container)return {}; // actual container query host is not yet available
    }
    return css::detail::computeRegisteredPrimitive(property,source,initial,context,refs.colors);
  }
}

#include <ladybyte/ui/detail/layer_cascade.h>

namespace ladybyte::ui::detail {
  struct RegisteredTypographyInput {
    BasicCssStyle origin,inherited,parent;
    float defaultFont{},parentFont{};
    std::optional<float> rootFont,imperativeFont;
    std::optional<text::LineHeight> defaultLine,imperativeLine;
    ViewportUnitReferences viewport;
    FontMetricProvider parentMetrics,rootMetrics;
    LineMetricProvider parentLine,rootLine;
    std::function<FontMetricProvider(const BasicCssStyle&,float)> measure;
    bool preferredDark{};
    std::function<std::optional<Color>(SystemColor,std::optional<ColorScheme>)> systemColorsForScheme;
  };
  struct RegisteredTypographyResult {
    css::CustomProperties variables;
    BasicCssStyle face;
    std::optional<float> fontSize;
    float effectiveFont{},rootFont{};
    FontMetricProvider metrics,rootMetrics;
    std::optional<text::LineHeight> lineHeight;
    LineMetricProvider line,rootLine;
    std::optional<ColorScheme> scheme;
  };

  inline std::string registeredPx(float size) {
    std::ostringstream stream;stream.imbue(std::locale::classic());
    stream<<std::setprecision(std::numeric_limits<float>::max_digits10)<<size<<"px";
    return stream.str();
  }

  // Shared typography prelude for registered custom properties. It can
  // be used by each native style backend with its existing measurement
  // service. The ordinary geometry/caption cascade receives the final
  // computed variables and these same references.
  template<class D,class CachedStyle>
  RegisteredTypographyResult registeredTypography(
      const std::vector<D>& ordered,const css::CustomProperties& inheritedVariables,
      const css::RegisteredProperties& registry,const RegisteredTypographyInput& input,CachedStyle cached) {
    using namespace css::detail;
    const DependencyKey fontKey{DependencyKind::FontSize,"font-size"},lineKey{DependencyKind::LineHeight,"line-height"},
      schemeKey{DependencyKind::ColorScheme,"color-scheme"};
    RegisteredTypographyResult result;result.face=input.origin;
    result.effectiveFont=input.imperativeFont.value_or(input.parentFont);
    result.rootFont=input.rootFont.value_or(result.effectiveFont);
    RegisteredPropertyEvaluation* transaction=nullptr;
    auto valueOf=[&](const css::Node& node){return transaction->substitute(node.value);};

    auto font=[&]()->std::optional<float> {
      auto value=transaction->external(fontKey,[&]()->std::optional<std::string>{
        result.fontSize=lazyCascadeFontSize(ordered,input.origin.fontSize,input.parentFont,
          input.rootFont.value_or(input.defaultFont),cached,valueOf,input.viewport,
          input.parentMetrics,input.rootMetrics?input.rootMetrics:input.parentMetrics,
          input.parentLine,input.rootLine?input.rootLine:input.parentLine);
        result.effectiveFont=input.imperativeFont.value_or(result.fontSize.value_or(input.defaultFont));
        return registeredPx(result.effectiveFont);
      });
      if(!value) {
        result.fontSize=input.parentFont;
        result.effectiveFont=input.imperativeFont.value_or(input.parentFont);
        return {};
      }
      return result.effectiveFont;
    };
    auto faceProperty=[&](std::string_view property) {
      const DependencyKey id{DependencyKind::FontAppearance,std::string(property)};
      auto valid=transaction->external(id,[&]()->std::optional<std::string>{
        lazyCascadeFontAppearanceProperty(result.face,ordered,property,input.origin,input.inherited,input.parent,cached,valueOf);
        return "ok";
      });
      if(!valid) {
        if(property=="font-family")result.face.family=input.inherited.family;
        else if(property=="font-weight")result.face.bold=input.inherited.bold;
        else result.face.italic=input.inherited.italic;
      }
    };
    auto face=[&] {
      for(const std::string_view property:{"font-family","font-weight","font-style"})faceProperty(property);
    };
    // Only measure a face actually requested by a metric-valued declaration.
    // Retain a stable provider for downstream geometry after the prelude.
    float measuredSize=-1;
    BasicCssStyle measuredFace;
    auto metrics=[&]()->FontMetricProvider {
      const float size=font().value_or(result.effectiveFont);face();
      if(!result.metrics||measuredSize!=size||measuredFace.family!=result.face.family||
         measuredFace.bold!=result.face.bold||measuredFace.italic!=result.face.italic) {
        measuredSize=size;measuredFace=result.face;
        result.metrics=input.measure?input.measure(result.face,size):FontMetricProvider{};
      }
      return result.metrics;
    };
    auto line=[&]()->std::optional<float> {
      auto value=transaction->external(lineKey,[&]()->std::optional<std::string>{
        const float size=font().value_or(result.effectiveFont);
        const auto localMetric=FontMetricProvider([&]{
          auto provider=metrics();return provider?provider():FontMetricReferences{};
        });
        FontLengthReferences lengths{input.parentFont,input.rootFont.value_or(size),size,input.viewport,
          input.parentMetrics,input.rootMetrics?input.rootMetrics:localMetric,localMetric,
          input.parentLine,input.rootLine?input.rootLine:input.parentLine,{}};
        result.lineHeight=lazyCascadeLineHeight(ordered,input.origin.lineHeight,input.parent.lineHeight,cached,valueOf,lengths);
        if(input.imperativeLine)result.lineHeight=input.imperativeLine;
        if(!result.lineHeight)result.lineHeight=input.defaultLine;
        // The returned provider must not capture the temporary transaction.
        result.line=lazyLineMetric(result.lineHeight,size,metrics());
        if(auto height=result.line())return registeredPx(*height);
        return {};
      });
      if(!value) {
        result.lineHeight=input.imperativeLine.value_or(input.parent.lineHeight.value_or(text::LineHeight{}));
        if(!input.imperativeLine&&!input.parent.lineHeight)result.lineHeight=input.defaultLine;
        result.line=lazyLineMetric(result.lineHeight,result.effectiveFont,metrics());
        return {};
      }
      return result.line?result.line():std::nullopt;
    };
    RegisteredCssReferences refs;
    refs.viewport=input.viewport;
    refs.elementFont=font;
    refs.rootFont=[&]()->std::optional<float>{return input.rootFont?input.rootFont:font();};
    refs.elementMetrics=[&]{auto provider=metrics();return provider?provider():FontMetricReferences{};};
    refs.rootMetrics=[&]{auto provider=input.rootMetrics?input.rootMetrics:metrics();return provider?provider():FontMetricReferences{};};
    // A typed lh also depends on the originating font size. Check that
    // dependency before entering line-height, so a font-size cycle does
    // not incorrectly unset an independent literal line-height.
    refs.elementLine=[&]()->std::optional<float>{
      if(!font())return {};
      return line();
    };
    refs.rootLine=[&]()->std::optional<float>{
      if(input.rootLine)return input.rootLine();
      if(!font())return {};
      return line();
    };
    auto resolveScheme=[&]()->std::optional<ColorScheme> {
      auto valid=transaction->external(schemeKey,[&]()->std::optional<std::string>{
        result.scheme=lazyCascadeColorScheme(ordered,input.origin,input.inherited,input.parent,cached,valueOf);
        return "ok";
      });
      if(!valid)result.scheme=input.inherited.colorScheme;
      return result.scheme;
    };
    refs.colors.darkScheme=[&]()->std::optional<bool> {
      auto scheme=resolveScheme();
      return scheme?scheme->usedDark(input.preferredDark).value_or(input.preferredDark):input.preferredDark;
    };
    refs.colors.system=[&](css::detail::SystemColor role)->std::optional<ComputedColor> {
      auto scheme=resolveScheme();
      return input.systemColorsForScheme?computedSrgb(input.systemColorsForScheme(role,scheme)):std::nullopt;
    };
    auto layers=registeredVariableLayers(ordered);
    RegisteredPropertyEvaluation computation(std::move(layers.specified),inheritedVariables,
      cssEnvironment(input.viewport),registry,[&](const auto& property,std::string_view value,bool initial,const auto& deps,auto&){
        return registeredPrimitiveValue(property,value,initial,deps,refs);
      },std::move(layers.fallbacks));
    transaction=&computation;
    (void)font();face();(void)line();
    (void)resolveScheme();
    result.variables=computation.all();
    result.rootFont=input.rootFont.value_or(result.effectiveFont);
    // Ensure a provider returned to the geometry cascade no longer
    // references this short-lived evaluation transaction.
    result.metrics=metrics();
    result.rootMetrics=input.rootMetrics?input.rootMetrics:result.metrics;
    if(!result.line)result.line=lazyLineMetric(result.lineHeight,result.effectiveFont,result.metrics);
    result.rootLine=input.rootLine?input.rootLine:result.line;
    return result;
  }
}
