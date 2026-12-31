#include "forced_palette_access.h"
#include <ladybyte/css.h>
#include <ladybyte/ui/detail/layer_cascade.h>
#include <ladybyte/ui/detail/registered_css.h>
#include <ladybyte/ui/detail/media_css.h>
#include <ladybyte/css/detail/number.h>
#include <ladybyte/ui/context.h>
#include <ladybyte/ui/text_input.h>
#include <ladybyte/ui/button.h>
#include <ladybyte/ui/radio_button.h>
#include <ladybyte/ui/detail/rich_css.h>
#include <ladybyte/ui/detail/system_colors.h>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <ranges>
#include <sstream>

namespace ladybyte::ui {
  namespace {

    animation::Seconds timeValue(std::string_view value, bool duration) {
      auto tokens = css::lex(value);
      if (tokens && tokens->size() == 2 && tokens->front().kind == css::TokenKind::Dimension
        && value.ends_with("s")) {
        bool ms = value.ends_with("ms");
        value.remove_suffix(ms ? 2 : 1);
        if (value.starts_with('+')) {
          value.remove_prefix(1);
        }
        double n{};
        if (css::detail::number(value,n) && (!duration || n >= 0)) {
          return animation::Seconds(ms ? n / 1000 : n);
        }
      }
      throw std::invalid_argument(
        duration ? "Expected nonnegative duration in s or ms" : "Expected delay in s or ms");
    }

    void applyDeclaration(detail::CssStyle& style, const css::Node& declaration, const detail::FontLengthReferences& fonts = {}) {
      const auto& key = declaration.name;
      const auto& value = declaration.value;
      if (key == "transition-property") {
        constexpr std::string_view properties[] = {"all",
          "none",
          "color",
          "background",
          "background-color",
          "placeholder-color",
          "border-color",
          "border-width",
          "border-radius",
          "width",
          "height",
          "gap",
          "padding",
          "margin",
          "font-size",
          "font-weight",
          "font-style",
          "font-family",
          "overflow",
          "background-image"};
        if (!std::ranges::contains(properties, value)) {
          throw std::invalid_argument("Unknown transition property");
        }
        style.property = value == "background" ? "background-color" : value;
      } else if (key == "transition-duration") {
        style.duration = timeValue(value, true);
      } else if (key == "transition-delay") {
        style.delay = timeValue(value, false);
      } else if (key == "transition-timing-function") {
        auto curve = css::parseTimingFunction(declaration);
        if (!curve) {
          throw std::invalid_argument(curve.error().message);
        }
        style.timing = *curve;
      } else if (detail::applyBasicDeclaration(style, declaration,fonts)) {
        // Shared value subset.
      } else if (key == "overflow" || key == "overflow-x" || key == "overflow-y") {
        if (value != "scroll" && value != "auto" && value != "hidden")
          throw std::invalid_argument("Expected overflow: auto, scroll or hidden");
        const bool enabled = value != "hidden";
        if (key != "overflow-y") style.scrollX = enabled;
        if (key != "overflow-x") style.scrollY = enabled;
      } else if (key == "scrollbar-width") {
        if (value == "auto") style.scrollbarWidth = ScrollbarWidth::Auto;
        else if (value == "thin") style.scrollbarWidth = ScrollbarWidth::Thin;
        else if (value == "none") style.scrollbarWidth = ScrollbarWidth::None;
        else throw std::invalid_argument("Expected scrollbar-width: auto, thin or none");
      } else if (key == "scrollbar-size") {
        if (value == "auto") style.scrollbarSize = 0.f;
        else {
          auto pixels = std::string_view(value);
          float size{};
          if (!pixels.ends_with("px"))
            throw std::invalid_argument("Expected scrollbar-size: auto or positive px");
          pixels.remove_suffix(2);
          if (!css::detail::number(pixels, size) || !(size > 0) || !std::isfinite(size))
            throw std::invalid_argument("Expected scrollbar-size: auto or positive px");
          style.scrollbarSize = size;
        }
      } else {
        throw std::invalid_argument("Unsupported CSS declaration: " + key + ": " + value);
      }
    }

    bool supportsDeclaration(std::string_view key) {
      return detail::supportsBasicDeclaration(key) || key == "background-image"
        || key == "transition-property" || key == "transition-duration" || key == "transition-delay"
        || key == "transition-timing-function" || key == "overflow" || key == "overflow-x"
        || key == "overflow-y" || key == "scrollbar-width" || key == "scrollbar-size";
    }

    void resetDeclaration(detail::CssStyle& style, const detail::CssStyle& base, std::string_view key) {
      if (detail::supportsBasicDeclaration(key)) detail::resetBasicDeclaration(style, base, key);
      else if (key == "transition-property") style.property = base.property;
      else if (key == "transition-duration") style.duration = base.duration;
      else if (key == "transition-delay") style.delay = base.delay;
      else if (key == "transition-timing-function") style.timing = base.timing;
      else if (key == "overflow" || key == "overflow-x" || key == "overflow-y") {
        if (key != "overflow-y") style.scrollX = base.scrollX;
        if (key != "overflow-x") style.scrollY = base.scrollY;
      } else if (key == "scrollbar-width") style.scrollbarWidth = base.scrollbarWidth;
      else if (key == "scrollbar-size") style.scrollbarSize = base.scrollbarSize;
    }

    // Validate static values on assignment, before replacing the previous
    // layer. Only real var() functions defer value validation to the cascade.
    void validateRule(const css::Node& rule, detail::CssStyle& staticStyle, bool requireBase,
        const Context::ImageLookup& lookup = {}) {
      for (const auto& d : rule.children) {
        if (d.kind == css::NodeKind::Declaration && css::customPropertyName(d.name)) {
          if (!css::validSubstitutionSyntax(d.value)) throw std::invalid_argument("Invalid custom property var()/env()");
          continue;
        }
        if (d.kind != css::NodeKind::Declaration)
          throw std::invalid_argument("Expected simple CSS declarations");
        if (css::hasSubstitution(d.value)) {
          if (!css::validSubstitutionSyntax(d.value)) throw std::invalid_argument("Invalid var()/env() syntax");
          if (!supportsDeclaration(d.name)) throw std::invalid_argument("Unsupported CSS declaration: " + d.name);
        } else if ((detail::cssWideValue(d.value)||detail::layerRollbackKeyword(d.value)) && supportsDeclaration(d.name)) {
          // CSS-wide values are resolved in cascade order.
        } else if (d.name == "background-image") {
          if (d.value == "none") continue;
          if (lookup) { (void)lookup(d.value); continue; }
          auto url = css::parseUrl(d, d.value);
          if (!url) throw std::invalid_argument(url.error().message);
          if (requireBase && !url->contains("://") && !d.sourceUri.contains("://"))
            throw std::invalid_argument("Relative background-image requires a base URI");
        } else if (detail::hasContextualValue(d.value)) {
          detail::CssStyle probe;
          applyDeclaration(probe,d,detail::validationFontLengths);
        } else applyDeclaration(staticStyle,d);
      }
    }

    bool dynamicRule(const css::Node& node) {
      return std::ranges::any_of(node.children, [](const auto& d) {
        return d.important || d.name == "direction" || detail::logicalDeclaration(d.name) || detail::cssWideValue(d.value) || detail::layerRollbackKeyword(d.value) || css::customPropertyName(d.name) || css::hasSubstitution(d.value) || detail::hasContextualValue(d.value);
      });
    }
    bool imageRule(const css::Node& node) {
      return std::ranges::any_of(node.children, [](const auto& d) { return d.name == "background-image"; });
    }

    void mergeStyle(detail::CssStyle& dest, const detail::CssStyle& src) {
      dest.merge(src);
      if (src.scrollX) dest.scrollX = src.scrollX;
      if (src.scrollY) dest.scrollY = src.scrollY;
      if (src.scrollbarWidth) dest.scrollbarWidth = src.scrollbarWidth;
      if (src.scrollbarSize) dest.scrollbarSize = src.scrollbarSize;
      if (src.property) dest.property = src.property;
      if (src.duration) dest.duration = src.duration;
      if (src.delay) dest.delay = src.delay;
      if (src.timing) dest.timing = src.timing;
    }

    struct Declaration {
        const css::Node* node{};
        const Context::ImageLookup* lookup{};
        const detail::CssStyle* staticStyle{};
        css::LayerRank layer;
        bool inlineStyle{};
    };
    struct ImageValue { Declaration declaration; std::string value; bool deferred{}; };
    using MeasureFont=std::function<detail::FontMetricReferences(const text::FontDescriptor&)>;
    detail::FontMetricReferences standaloneMetrics(const text::FontDescriptor& font) {
      static thread_local text::TextLayoutEngine engine;
      return detail::cssFontMetrics(engine.fontMetrics(font),font.size);
    }
    text::FontDescriptor styledDescriptor(text::FontDescriptor font,const detail::BasicCssStyle& appearance,float size) {
      font.size=size;
      if(appearance.family)font.family=*appearance.family;
      if(appearance.bold)font.bold=*appearance.bold;
      if(appearance.italic)font.italic=*appearance.italic;
      return font;
    }
    Color systemColorForTheme(const Theme& theme,const Theme* active,detail::SystemColor role,
      std::optional<detail::ColorScheme> scheme) {
      using C=detail::SystemColor;
      const bool preferred=theme.palette&&theme.palette->dark;
      if(active&&scheme)if(auto dark=scheme->usedDark(preferred);dark&&*dark!=preferred)
        if(auto tokens=active->tokens(*dark))return detail::themeSystemColor(*tokens,role);
      if(theme.palette)return detail::themeSystemColor(*theme.palette,role);
      // The legacy SDL renderer has no OS system palette. Its own actual
      // widget theme is the UA palette; map missing roles to related ones.
      const auto button=theme.resolve(Type::Button,{}),field=theme.resolve(Type::TextInput,{});
      switch(role) {
        case C::Canvas:return theme.panel.background;
        case C::CanvasText:return theme.label.foreground;
        case C::ButtonFace:return button.background;
        case C::ButtonText:return button.foreground;
        case C::ButtonBorder:return button.border;
        case C::Field:return field.background;
        case C::FieldText:return field.foreground;
        case C::GrayText:return theme.disabled;
        case C::Highlight:case C::SelectedItem:return theme.pressed;
        case C::HighlightText:case C::SelectedItemText:return detail::contrastingSystemInk(theme.pressed);
        case C::Mark:return theme.hover;
        case C::MarkText:return detail::contrastingSystemInk(theme.hover);
        case C::AccentColor:case C::LinkText:case C::ActiveText:case C::VisitedText:return theme.focus;
        case C::AccentColorText:return detail::contrastingSystemInk(theme.focus);
      }
      return theme.label.foreground;
    }
    using SystemLookup=std::function<Color(detail::SystemColor,std::optional<detail::ColorScheme>)>;
    detail::SystemColorResolver systemResolver(const Context* context,std::optional<detail::ColorScheme> scheme) {
      return [context,scheme](detail::SystemColor role) {
        if(auto palette=detail::ForcedPaletteAccess::palette(context))return *palette->get(role);
        return context?systemColorForTheme(context->theme(),context->activeTheme().get(),role,scheme):
          systemColorForTheme(Theme{},nullptr,role,scheme);
      };
    }

    struct Computed {
        detail::CssStyle style;
        css::CustomProperties variables;
        std::optional<ImageValue> image;
        std::optional<float> effectiveFont, rootFont;
        std::optional<Color> effectiveForeground;
        std::optional<detail::ComputedColor> effectiveForegroundValue;
        detail::FontMetricProvider metric,rootMetric;
        detail::LineMetricProvider lineMetric,rootLineMetric;
    };
    Computed compute(const Computed& parent, const std::vector<Declaration>& declarations,
        std::optional<Direction> direction, Direction fallback, Type type, text::FontDescriptor defaultFont,
        std::optional<text::FontDescriptor> imperativeFont,Color defaultForeground,ViewportUnitReferences viewport={},MeasureFont measure=standaloneMetrics,SystemLookup systemLookup={},bool preferredDark=false,
        std::function<Color(std::optional<detail::ColorScheme>)> defaultInk={},
        const css::RegisteredProperties* registrations=nullptr) {
      Computed result;
      std::vector<Declaration> reordered;
      if(detail::needsAuthorOrdering(declarations)) {
        reordered=declarations;
        detail::orderAuthorDeclarations(reordered);
      }
      const auto& ordered=reordered.empty()?declarations:reordered;
      const auto environment=detail::cssEnvironment(viewport);
      detail::CssStyle inherited;
      inherited.inheritText(parent.style);
      inherited.foregroundInherits=bool(inherited.foreground||inherited.foregroundCurrentColor||
        inherited.foregroundSystem||inherited.foregroundExpression);
      result.style = inherited;
      if (isList(type)) result.style.listStyleType = type == Type::Ol ? ListStyle::Decimal : ListStyle::Disc;
      if (direction) result.style.direction = direction;
      const float parentFont=parent.effectiveFont.value_or(defaultFont.size);
      const float rootForFont=parent.rootFont.value_or(defaultFont.size);
      const auto initialMetric=detail::lazyFontMetrics([measure,defaultFont]{return measure(defaultFont);});
      const auto parentMetric=parent.metric?parent.metric:initialMetric;
      const auto rootForFontMetric=parent.rootMetric?parent.rootMetric:initialMetric;
      const auto initialLine=detail::lazyLineMetric(defaultFont.lineHeight,defaultFont.size,initialMetric);
      const auto parentLine=parent.lineMetric?parent.lineMetric:initialLine;
      const auto rootForFontLine=parent.rootLineMetric?parent.rootLineMetric:initialLine;
      std::optional<detail::RegisteredTypographyResult> typed;
      if(registrations&&!registrations->empty()) {
        detail::RegisteredTypographyInput input{.origin=result.style,.inherited=inherited,.parent=parent.style,
          .defaultFont=defaultFont.size,.parentFont=parentFont,.rootFont=parent.rootFont,
          .imperativeFont=imperativeFont?std::optional(imperativeFont->size):std::nullopt,
          .defaultLine=defaultFont.lineHeight,.imperativeLine=imperativeFont?imperativeFont->lineHeight:std::nullopt,
          .viewport=viewport,.parentMetrics=parentMetric,.rootMetrics=parent.rootMetric,
          .parentLine=parentLine,.rootLine=parent.rootLineMetric,
          .measure=[measure,defaultFont,imperativeFont](const detail::BasicCssStyle& face,float size) {
            const auto descriptor=imperativeFont.value_or(styledDescriptor(defaultFont,face,size));
            return detail::lazyFontMetrics([measure,descriptor]{return measure(descriptor);});
          },.preferredDark=preferredDark,.systemColorsForScheme=[systemLookup](detail::SystemColor role,std::optional<detail::ColorScheme> scheme) {
            return std::optional(systemLookup?systemLookup(role,scheme):systemColorForTheme(Theme{},nullptr,role,scheme));
          }};
        typed=detail::registeredTypography(ordered,parent.variables,*registrations,input,[](const Declaration& d){return d.staticStyle;});
        result.variables=std::move(typed->variables);
      } else result.variables=detail::computeLayerVariables(ordered,parent.variables,environment);
      const bool rollback=detail::hasComputedLayerRollback(ordered,result.variables,environment);
      auto valueOf=[&](const css::Node& node) {
        return css::hasSubstitution(node.value)?css::substituteFunctions(node.value,result.variables,environment):std::optional(node.value);
      };
      // Resolve direction with the same property-specific layer rollback,
      // before expanding physical axes in the ordinary declaration pass.
      const auto directionBase=result.style;
      auto computedDirection=directionBase;
      detail::applyLayerCascade(computedDirection,directionBase,ordered,rollback,
        [&](auto& state,const Declaration& d,const auto& lower) {
          if(!d.node||d.node->name!="direction")return;
          auto value=valueOf(*d.node);
          const bool layerReset=value&&detail::layerRollbackKeyword(*value);
          if(layerReset)value="revert";
          detail::applyComputedBasicDeclaration(state,inherited,parent.style,*d.node,std::move(value),
            layerReset?&lower:&directionBase);
        });
      const auto resolvedDirection=computedDirection.direction.value_or(fallback);
      const auto fontSize=typed?typed->fontSize:detail::cascadeFontSize(ordered,result.variables,rollback,
        result.style.fontSize,parentFont,rootForFont,[](const Declaration& d){return d.staticStyle;},viewport,parentMetric,rootForFontMetric,parentLine,rootForFontLine);
      result.effectiveFont=typed?typed->effectiveFont:imperativeFont?imperativeFont->size:fontSize.value_or(defaultFont.size);
      result.rootFont=typed?typed->rootFont:parent.rootFont.value_or(*result.effectiveFont);
      const auto face=typed?typed->face:detail::cascadeFontAppearance(ordered,result.variables,rollback,result.style,inherited,parent.style,
        [](const Declaration& d){return d.staticStyle;},environment);
      const auto descriptor=imperativeFont.value_or(styledDescriptor(defaultFont,face,*result.effectiveFont));
      result.metric=typed?typed->metrics:detail::lazyFontMetrics([measure,descriptor]{return measure(descriptor);});
      result.rootMetric=typed?typed->rootMetrics:parent.rootMetric?parent.rootMetric:result.metric;
      detail::FontLengthReferences fonts{parentFont,result.rootFont,result.effectiveFont,viewport,
        parentMetric,result.rootMetric,result.metric,parentLine,rootForFontLine,{}};
      // Line-height is computed after font size/face, before any geometry consuming lh.
      auto line=typed?typed->lineHeight:detail::cascadeLineHeight(ordered,result.variables,rollback,result.style.lineHeight,parent.style.lineHeight,
        [](const Declaration& d){return d.staticStyle;},fonts);
      if(imperativeFont&&imperativeFont->lineHeight)line=imperativeFont->lineHeight;
      if(!line)line=defaultFont.lineHeight;
      result.lineMetric=typed?typed->line:detail::lazyLineMetric(line,result.effectiveFont,result.metric);
      result.rootLineMetric=typed?typed->rootLine:parent.rootLineMetric?parent.rootLineMetric:result.lineMetric;
      fonts.elementLine=result.lineMetric;fonts.rootLine=result.rootLineMetric;
      const auto finalScheme=typed?typed->scheme:detail::cascadeColorScheme(ordered,result.variables,rollback,result.style,inherited,parent.style,
        [](const Declaration& d){return d.staticStyle;},environment);
      fonts.darkScheme=finalScheme?finalScheme->usedDark(preferredDark).value_or(preferredDark):preferredDark;
      struct Surface {
        detail::CssStyle style;
        std::optional<ImageValue> image;
      };
      Surface surface{std::move(result.style),{}};
      const Surface authorBase=surface;
      detail::applyLayerCascade(surface,authorBase,ordered,rollback,
        [&](Surface& state,const Declaration& d,const Surface& lower) {
          if(d.staticStyle){mergeStyle(state.style,*d.staticStyle);return;}
          const auto& node=*d.node;
          if(css::customPropertyName(node.name)||node.name=="font-size"||node.name=="line-height")return;
          const bool deferred=css::hasSubstitution(node.value);
          auto value=valueOf(node);
          const bool layerReset=value&&detail::layerRollbackKeyword(*value);
          if(layerReset)value="revert";
          const auto& resetBase=layerReset?lower:authorBase;
          if (node.name=="all") {
            detail::applyComputedBasicDeclaration(state.style,inherited,parent.style,node,value,&resetBase.style,fonts);
            auto word=value.value_or("unset");
            for(auto& c:word)if(c>='A'&&c<='Z')c+='a'-'A';
            if(word=="inherit")state.image=parent.image;
            else if(layerReset)state.image=lower.image;
            else state.image.reset();
            const auto& base=word=="inherit"?parent.style:word=="revert"?resetBase.style:detail::CssStyle{};
            for(auto property:{"transition-property","transition-duration","transition-delay",
                "transition-timing-function","overflow","scrollbar-width"})
              resetDeclaration(state.style,base,property);
          } else if (node.name=="background-image") {
            if(layerReset)state.image=lower.image;
            else if (value && detail::cssWideValue(*value)) {
              auto word=*value; for(auto& c:word)if(c>='A'&&c<='Z')c+='a'-'A';
              if(word=="inherit")state.image=parent.image;else state.image.reset();
            } else if(!value||value->empty()||*value=="none")state.image.reset();
            else if(d.lookup&&*d.lookup)state.image=ImageValue{d,std::move(*value),deferred};
            else if(auto url=css::parseUrl(node,*value);url&&(url->contains("://")||node.sourceUri.contains("://")))
              state.image=ImageValue{d,std::move(*value),deferred};
            else state.image.reset();
          } else if(detail::logicalDeclaration(node.name))
            detail::applyLogicalDeclaration(state.style,inherited,parent.style,node,std::move(value),resolvedDirection,&resetBase.style,fonts);
          else if(node.name=="direction"||((layerReset||detail::cssWideValue(node.value))&&detail::supportsBasicDeclaration(node.name)))
            detail::applyComputedBasicDeclaration(state.style,inherited,parent.style,node,std::move(value),&resetBase.style,fonts);
          else if(!deferred&&!layerReset&&!detail::cssWideValue(node.value)&&!detail::hasContextualValue(node.value))applyDeclaration(state.style,node,fonts);
          else if(detail::supportsBasicDeclaration(node.name))
            detail::applyComputedBasicDeclaration(state.style,inherited,parent.style,node,std::move(value),&resetBase.style,fonts);
          else if(value&&detail::cssWideValue(*value)) {
            auto word=*value;for(auto& c:word)if(c>='A'&&c<='Z')c+='a'-'A';
            resetDeclaration(state.style,word=="inherit"?parent.style:
              word=="revert"?resetBase.style:detail::CssStyle{},node.name);
          } else if(!value||value->empty())resetDeclaration(state.style,inherited,node.name);
          else {
            auto next=state.style;auto computed=node;computed.value=std::move(*value);
            try {applyDeclaration(next,computed,fonts);state.style=std::move(next);}
            catch(const std::invalid_argument&) {resetDeclaration(state.style,inherited,node.name);}
          }
        });
      result.style=std::move(surface.style);result.style.fontSize=fontSize;result.style.lineHeight=line;result.image=std::move(surface.image);
      if(typed) {
        result.style.family=face.family;result.style.bold=face.bold;result.style.italic=face.italic;
        result.style.colorScheme=finalScheme;
      }
      result.style.resolveSystemColors([&](detail::SystemColor role) {
        return systemLookup?systemLookup(role,result.style.colorScheme):
          systemColorForTheme(Theme{},nullptr,role,result.style.colorScheme);
      });
      // color: currentcolor uses the parent's used color. The root falls
      // back to its own native/theme foreground. Inherited symbolic color
      // continues to follow the parent's refreshed effective value.
      if(result.style.foregroundCurrentColor) {
        result.style.foreground=parent.effectiveForeground;
        result.style.foregroundValue=parent.effectiveForegroundValue;
        result.style.foregroundComputedSystem=parent.style.foregroundComputedSystem;
      }
      if(defaultInk)defaultForeground=defaultInk(result.style.colorScheme);
      result.style.resolveForegroundExpression(parent.effectiveForegroundValue?parent.effectiveForegroundValue:
        detail::computedSrgb(defaultForeground));
      result.effectiveForeground=result.style.foreground.value_or(defaultForeground);
      result.effectiveForegroundValue=result.style.foregroundValue?result.style.foregroundValue:
        detail::computedSrgb(result.effectiveForeground);
      result.style.resolveContextColors(result.effectiveForegroundValue);
      return result;
    }
  }  // namespace

  css::SupportsEnvironment detail::sdlSupportsEnvironment() {
    return {[](std::string_view property,std::string_view value) {
      // SDL has a complete used-color projection and an actual host
      // activation path. Feature support describes renderer capability,
      // not whether this particular OS/user has enabled a contrast theme.
      // Use the ordinary SDL validator for this property; the portable
      // Apple basic capability remains conservative until its host
      // enforcement contract is complete.
      if(property!="forced-color-adjust"&&
         ((property.starts_with("--")&&property.size()>2)||detail::supportsBasicDeclaration(property)))
        return detail::supportsBasicValue(property,value);
      if(!supportsDeclaration(property)||value.empty())return false;
      try {
        css::Node rule{css::NodeKind::StyleRule};
        rule.children.push_back({css::NodeKind::Declaration,{},std::string(property),std::string(value)});
        detail::CssStyle probe;
        // Test the actual SDL declaration grammar without invoking a
        // packaged image loader or requiring a source URI.
        validateRule(rule,probe,false);
        return true;
      } catch(const std::invalid_argument&) {
        return false;
      }
    },detail::supportsSelector};
  }

  void detail::CssStyle::apply(Style& s, SizeReference containingBlock) const {
    if (direction) {
      s.direction = *direction;
      s.textDirection = direction;
    }
    if (colorScheme) s.colorScheme=colorScheme;
    if (forcedColorAdjust) s.forcedColorAdjust=*forcedColorAdjust;
    s.foregroundComputedSystem=foregroundComputedSystem;
    s.backgroundComputedSystem=backgroundComputedSystem;
    s.placeholderComputedSystem=placeholderComputedSystem;
    s.foregroundInherits=foregroundInherits;
    if (listStyleType) s.listStyleType = listStyleType;
    if (property) {
      s.transition.property = *property;
    }
    if (duration) {
      s.transition.duration = *duration;
    }
    if (delay) {
      s.transition.delay = *delay;
    }
    if (timing) {
      s.transition.timing = *timing;
    }
    if (placeholder) {
      s.placeholder = *placeholder;
    }
    if (foreground) {
      s.foreground = *foreground;
    }
    if(placeholderFromText)s.placeholder=s.foreground;
    if (backgroundCurrentColor) {
      s.backgroundCurrentColor=true;
      s.background=s.foreground;
    } else if (background) {
      s.backgroundCurrentColor=false;
      s.background = *background;
    }
    mergeFrame(s.frame, frame);
    if (gap) {
      s.gap = *gap;
    }
    if (padding) {
      s.padding = resolvedPadding(s.padding,containingBlock);
    }
    if (family) {
      s.font.family = *family;
    }
    if (backgroundImage) {
      s.backgroundImage = backgroundImage;
    }
    if (fontSize) {
      s.font.size = *fontSize;
    }
    if(lineHeight)s.font.lineHeight=lineHeight;
    if (bold) {
      s.font.bold = *bold;
    }
    if (italic) {
      s.font.italic = *italic;
    }
    if (scrollX || scrollY) {
      // Resolve both axes before updating the legacy aggregate boolean, so a
      // higher-specificity longhand never enables the other axis by accident.
      const bool x = scrollX.value_or(s.scrollX.value_or(s.scrollable));
      const bool y = scrollY.value_or(s.scrollY.value_or(s.scrollable));
      s.scrollX = x;
      s.scrollY = y;
      s.scrollable = x || y;
    }
    if (scrollbarWidth) s.scrollbarWidth = *scrollbarWidth;
    if (scrollbarSize) s.scrollbarSize = *scrollbarSize;
    if (widthSet || width || percentages.width || percentages.widthMath) {
      s.width = width;
    }
    if (heightSet || height || percentages.height || percentages.heightMath) {
      s.height = height;
    }
    s.minWidth=minWidth; s.maxWidth=maxWidth; s.minHeight=minHeight; s.maxHeight=maxHeight;
    s.percentages=percentages;
    s.spacingPercentages=spacingPercentages;
    s.alignSelf=alignSelf;
    if (margin) {
      s.margin = resolvedMargin(s.margin.value_or(Insets{}),containingBlock);
    }
  }

  struct detail::InlineCss {
      css::Node declarations;
      CssStyle staticStyle;
      bool raw{};
      void append(std::vector<Declaration>& result) const {
        if (raw) for (const auto& d : declarations.children) result.push_back({.node=&d,.inlineStyle=true});
        else result.push_back({.staticStyle=&staticStyle,.inlineStyle=true});
      }
  };

  void Element::setCss(std::string_view declarations) {
    setCssFrom(declarations, {});
  }

  void Element::setCssFrom(std::string_view declarations, std::string baseUri) {
    if (type_ == Type::MenuBar) {
      throw std::invalid_argument("MenuBar does not accept CSS");
    }
    auto parsed = css::parse("*{" + std::string(declarations) + "}");
    if (!parsed) {
      throw std::invalid_argument(parsed.error().message);
    }
    if (parsed->rules.size() != 1) {
      throw std::invalid_argument("Expected inline declarations");
    }
    auto& rule = parsed->rules.front();
    if (rule.kind != css::NodeKind::StyleRule || rule.name != "*")
      throw std::invalid_argument("Expected inline declarations");
    for (auto& d : rule.children) d.sourceUri = baseUri;
    detail::CssStyle next;
    validateRule(rule,next,true);
    const bool raw = dynamicRule(rule) || imageRule(rule);
    inlineCss_ = std::make_shared<detail::InlineCss>(detail::InlineCss{std::move(rule),std::move(next),raw});
    invalidateLayout();
  }

  void Element::applyInlineCss(Style& style, SizeReference containingBlock) const {
    std::vector<const Element*> ancestors;
    for (auto e = this; e; e = e->parent_) ancestors.push_back(e);
    Computed result;
    for (auto e : ancestors | std::views::reverse) {
      std::vector<Declaration> declarations;
      if (e->inlineCss_) e->inlineCss_->append(declarations);
      result = compute(result,declarations,e->direction_,style.direction,e->type_,
        Theme{}.resolve(e->type_,e->state()).font,e->font_,Theme{}.resolve(e->type_,e->state()).foreground);
    }
    result.style.apply(style,containingBlock);
  }

  void Context::setStyleSheet(std::string_view source) {
    setStyleSheetFrom(source, {});
  }

  void Context::setStyleSheetFrom(std::string_view source, std::string baseUri) {
    auto parsed = css::parse(source);
    if (!parsed) {
      throw std::invalid_argument(parsed.error().message);
    }
    const auto supports=css::compileSupportsSelection(*parsed,detail::sdlSupportsEnvironment());
    auto prepare=[&](auto&& self,css::Node& node)->void {
      // A false feature test must not validate or load unsupported images.
      if(css::isSupportsRule(node)&&!supports.matches(node.value))return;
      if(node.kind!=css::NodeKind::Declaration) {
        for(auto& child:node.children)self(self,child);
        return;
      }
      node.sourceUri=baseUri;
      if(node.name!="background-image" || node.value=="none" || css::hasSubstitution(node.value) ||
         (detail::cssWideValue(node.value)||detail::layerRollbackKeyword(node.value)))return;
      if(!images_)throw std::invalid_argument("Bind a resource loader for background-image");
      auto url=css::parseUrl(node,node.value);
      if(!url)throw std::invalid_argument(url.error().message);
      if(!url->contains("://")&&!baseUri.contains("://"))
        throw std::invalid_argument("Relative background-image requires a base URI");
    };
    for(auto& rule:parsed->rules)prepare(prepare,rule);
    applyStyleSheet(*parsed, {});
  }

  struct detail::Sheet {
      struct Rule : CssSelector {
          CssStyle style;
          css::Node declarations;
          bool dynamic{}, raw{};
          PseudoElement pseudo=PseudoElement::None;
          std::size_t layerOrdinal{};
          ScopePath scopes;
      };

      Context::StyleSource source;
      Context::ImageLookup lookup;
      std::vector<Rule> rules;
      bool hasLayers{},hasRegistrations{},hasMedia{};
      css::SupportsSelection supports;

      explicit Sheet(Context::StyleSource input, const Context::ImageLookup& images = {})
        : source(std::move(input)), lookup(images) {
        if (!source.sheet) {
          throw std::invalid_argument("Missing stylesheet");
        }

        if(css::hasNesting(*source.sheet)) {
          if(!source.fontFaces.empty())
            throw std::invalid_argument("Font-face metadata requires nesting-expanded stylesheet syntax");
          auto expanded=css::expandNesting(*source.sheet);
          if(!expanded)throw std::invalid_argument(expanded.error().message);
          source.sheet=std::make_shared<css::Stylesheet>(std::move(*expanded));
        }

        // Retain the legacy synchronous lookup results from validation;
        // only genuinely deferred image values need a subsequent lookup.
        auto cached = std::make_shared<std::map<std::string,graphics::ImageResource>>();
        Context::ImageLookup validateImages;
        if (images) validateImages = [&](const std::string& value) {
          auto found = cached->find(value);
          if (found != cached->end()) return found->second;
          auto resource = images(value);
          cached->emplace(value,resource);
          return resource;
        };
        css::LayerRegistry registry;
        hasMedia=containsMedia(*source.sheet);
        supports=css::compileSupportsSelection(*source.sheet,detail::sdlSupportsEnvironment());
        auto flattened=registry.appendAllMedia(*source.sheet,supports);
        hasLayers=registry.hasLayers();
        std::size_t faceIndex=0;
        for (std::size_t i=0;i<flattened.size();++i) {
          const auto& node=*flattened[i].rule;
          if(node.kind==css::NodeKind::AtRule&&node.name=="property") {
            validateNativeRegistration(node);
            hasRegistrations=true;
            continue;
          }
          if(node.kind==css::NodeKind::AtRule&&node.name=="font-face") {
            if(!source.loadFontFace||faceIndex>=source.fontFaces.size()||
               source.fontFaces[faceIndex].layerOrdinal!=flattened[i].sourceOrdinal)
              throw std::invalid_argument("Bind a packaged font-face loader");
            ++faceIndex;
            continue;
          }
          if (node.kind != css::NodeKind::StyleRule) {
            throw std::invalid_argument("Expected CSS style rule");
          }
          auto scopes=compileScopePath(flattened[i].scopes);
          auto selector=parseScopedSelector(node.name,!scopes.empty());
          for(auto pseudo:{PseudoElement::None,PseudoElement::Before,PseudoElement::After,PseudoElement::Placeholder,PseudoElement::Marker,PseudoElement::Backdrop}) {
            Rule rule;
            static_cast<CssSelector&>(rule)=selector.forPseudo(pseudo);
            if(rule.arms.empty())continue;
            rule.pseudo=pseudo;
            rule.layerOrdinal=flattened[i].sourceOrdinal;
            rule.scopes=scopes;
            rule.declarations=node;
            if(pseudo==PseudoElement::None) {
              validateRule(node,rule.style,false,validateImages);
              rule.dynamic=dynamicRule(node);
              rule.raw=rule.dynamic||imageRule(node);
            } else {
              for(const auto& arm:rule.arms) {
                const auto& subject=arm.compounds.back();
                if(subject.inlineType||(subject.type&&!presentationHost(pseudo,*subject.type)))
                  throw std::invalid_argument("Unsupported originating widget for presentation pseudo-element");
              }
              const bool boxes=std::ranges::all_of(rule.arms,[](const auto& arm){
                const auto& subject=arm.compounds.back();
                return subject.type&&generatedContainerHost(*subject.type);
              });
              if(pseudo==PseudoElement::Placeholder||pseudo==PseudoElement::Marker)validateColorPseudoDeclarations(node);
              else if(pseudo==PseudoElement::Backdrop)validateBackdropDeclarations(node);
              else validateGeneratedDeclarations(node,boxes);
              // Generated content can change intrinsic text size on state changes.
              rule.dynamic=rule.raw=true;
            }
            rules.push_back(std::move(rule));
          }
        }
        if(faceIndex!=source.fontFaces.size())throw std::invalid_argument("Unmatched font-face metadata");
        if (images) lookup = [images,cached](const std::string& value) {
          auto found = cached->find(value);
          return found != cached->end() ? found->second : images(value);
        };
      }
  };

  namespace {
    // All active sheets establish the same author layer order, even sheets
    // containing no font faces. Name collisions use normal layer/source
    // priority, never selector specificity or !important.
    class FontCascade {
      struct Candidate {
        const Context::StyleSource* source{};
        std::size_t index{};
        css::LayerRank layer;
      };
      std::vector<Candidate> candidates_;
      std::vector<const Context::StyleSource*> legacy_;
      static bool sameFamily(std::string_view a,std::string_view b) {
        auto fold=[](char c){return c>='A'&&c<='Z'?c+'a'-'A':c;};
        return std::ranges::equal(a,b,[&](char x,char y){return fold(x)==fold(y);});
      }
    public:
      explicit FontCascade(const std::vector<const detail::Sheet*>& sheets,const css::MediaEnvironment& media) {
        const bool packaged=std::ranges::any_of(sheets,[](auto sheet){return !sheet->source.fontFaces.empty();});
        css::LayerRegistry registry;
        for(auto sheet:sheets) {
          const auto& source=sheet->source;
          if(source.font)legacy_.push_back(&source);
          if(!packaged)continue;
          auto ranks=detail::selectAuthorLayers(registry,*source.sheet,sheet->hasLayers,sheet->hasMedia,media,sheet->supports);
          for(std::size_t i=0;i<source.fontFaces.size();++i) {
            const auto& face=source.fontFaces[i];
            if(auto layer=ranks.layer(face.layerOrdinal))
              candidates_.push_back({&source,i,layer->empty()?css::LayerRegistry::unlayered():std::move(*layer)});
          }
        }
        // Stable sort preserves flattened source order inside equal layers.
        std::ranges::stable_sort(candidates_,{},&Candidate::layer);
      }
      std::string resolve(std::string family,bool bold,bool italic) const {
        for(const auto& candidate:candidates_|std::views::reverse) {
          const auto& face=candidate.source->fontFaces[candidate.index];
          if(face.bold!=bold||face.italic!=italic||!sameFamily(face.family,family))continue;
          if(auto resolved=candidate.source->loadFontFace(candidate.index))return *resolved;
        }
        for(const auto* source:legacy_)family=source->font(family,bold,italic);
        return family;
      }
    };
  }

  void Context::applyStyleSheet(const css::Stylesheet& sheet, const ImageLookup& images) {
    local_ = std::make_shared<detail::Sheet>(StyleSource{std::make_shared<css::Stylesheet>(sheet)},
      images);
    propertyRegistry_.reset();
    ++revision_;
    layoutDirty_ = paintDirty_ = true;
  }

  void Context::setHead(document::Head head) {
    checkMutation();
    if (root_ || driver_) throw std::logic_error("Set document Head before mounting UI");
    decltype(documentStyles_) next;
    for (const auto& source : head.styles()) {
      if (source.linked) {
        next.push_back(acquire(identity_ ? identity_(source.value) : source.value));
      } else {
        auto parsed = css::parse(source.value);
        if (!parsed) throw std::invalid_argument(parsed.error().message);
        next.push_back(std::make_shared<detail::Sheet>(StyleSource{
          std::make_shared<css::Stylesheet>(std::move(*parsed))}));
      }
    }
    if (onDocumentTitle) onDocumentTitle(head.title());
    head_ = std::move(head);
    documentStyles_ = std::move(next);
    propertyRegistry_.reset();
    layoutDirty_ = paintDirty_ = true;
  }

  void Context::setStyleLoader(StyleLoader loader, ImageResolver images, StyleIdentity identity) {
    identity_ = std::move(identity);
    propertyRegistry_.reset();
    ++revision_;
    images_ = std::move(images);
    loader_ = std::move(loader);
  }

  std::shared_ptr<detail::Sheet> Context::acquire(const std::string& uri) {
    if (!loader_) {
      throw std::logic_error("Install a stylesheet loader before attaching " + uri);
    }
    auto& weak = sheets_[uri];
    if (auto existing = weak.lock()) {
      return existing;
    }
    auto sheet = std::make_shared<detail::Sheet>(loader_(uri));
    weak = sheet;
    return sheet;
  }

  void Context::replaceStyleSheets(std::vector<std::string> uris) {
    decltype(attached_) next;
    std::vector<std::string> unique;
    for (auto& uri : uris) {
      if (identity_) {
        uri = identity_(uri);
      }
      if (std::ranges::contains(unique, uri)) {
        continue;
      }
      unique.push_back(uri);
      next.push_back(acquire(uri));
    }
    attached_ = std::move(next);
    globals_ = std::move(unique);
    propertyRegistry_.reset();
    layoutDirty_ = paintDirty_ = true;
  }

  void Context::attachStyleSheet(std::string uri) {
    if (identity_) {
      uri = identity_(uri);
    }
    if (std::ranges::contains(globals_, uri)) {
      return;
    }
    attached_.push_back(acquire(uri));
    globals_.push_back(std::move(uri));
    propertyRegistry_.reset();
    layoutDirty_ = paintDirty_ = true;
  }

  void Context::detachStyleSheet(const std::string& uri) {
    auto next = globals_;
    std::erase(next, identity_ ? identity_(uri) : uri);
    replaceStyleSheets(std::move(next));
  }

  void Context::reloadStyleSheets() {
    std::vector<std::pair<std::shared_ptr<detail::Sheet>, detail::Sheet>> updates;
    std::vector<std::pair<std::shared_ptr<detail::Sheet>,StyleSource>> fontUpdates;
    std::vector<const detail::Sheet*> componentSheets;
    auto visit=[&](auto&& self,Element* element)->void {
      if(!element)return;
      for(const auto& sheet:element->scoped_)componentSheets.push_back(sheet.get());
      if(auto* panel=dynamic_cast<Panel*>(element))
        for(auto* child:panel->childElements())self(self,child);
    };
    visit(visit,root_.get());
    for (auto& [uri, weak] : sheets_) {
      if (auto live = weak.lock()) {
        auto next = loader_(uri);
        if (next.sheet != live->source.sheet) {
          detail::Sheet replacement(std::move(next));
          if(replacement.hasRegistrations&&std::ranges::contains(componentSheets,live.get()))
            throw std::invalid_argument("Move registered properties to a global stylesheet");
          updates.emplace_back(live,std::move(replacement));
        } else fontUpdates.emplace_back(live,std::move(next));
      }
    }
    propertyRegistry_.reset();
    ++revision_;
    for (auto& [live, next] : updates) {
      *live = std::move(next);
    }
    for(auto& [live,next]:fontUpdates) {
      live->source.font=std::move(next.font);
      live->source.loadFontFace=std::move(next.loadFontFace);
    }
    layoutDirty_ = paintDirty_ = true;
  }

  void Element::setStyleScope(std::vector<std::string> uris) {
    decltype(scoped_) next;
    if (context_) {
      for (auto& uri : uris) {
        if (document::isInlineStyleSource(uri)) {
          const auto css = document::inlineStyleText(uri);
          document::validateRuntimeStyle(css);
          auto parsed = css::parse(css);
          if (!parsed) throw std::invalid_argument(parsed.error().message);
          next.push_back(std::make_shared<detail::Sheet>(Context::StyleSource{
            std::make_shared<css::Stylesheet>(std::move(*parsed))}));
          continue;
        }
        if (context_->identity_) {
          uri = context_->identity_(uri);
        }
        auto sheet=context_->acquire(uri);
        if(sheet->hasRegistrations)throw std::invalid_argument("Move registered properties to a global stylesheet");
        next.push_back(std::move(sheet));
      }
    }
    scope_ = std::move(uris);
    scoped_ = std::move(next);
    invalidateLayout();
  }

  void Element::clearStyleScope() {
    scope_.reset();
    scoped_.clear();
    invalidateLayout();
  }

  struct detail::RichCascade {
      css::CustomProperties properties;
      css::RegisteredProperties registrations;
      std::vector<std::shared_ptr<detail::Sheet>> sheets;
      detail::BasicCssStyle paragraph;
      std::optional<Color> authorForeground,authorBackground;
      std::optional<float> rootFont;
      detail::FontMetricProvider rootMetric;
      detail::LineMetricProvider rootLineMetric;
      const Element* scope{};
      size_t globalSheets{};
  };

  void Element::invalidateAttributeChange() {
    // Preserve the paint-only toggle path unless attribute or control-state
    // rules may change geometry here or on another retained element.
    auto affects=[](const auto& sheet){
      return sheet&&std::ranges::any_of(sheet->rules,[](const auto& rule){return !rule.scopes.empty()||rule.hasAttributeTests()||rule.hasControlStatePseudo();});
    };
    if(context_&&(affects(context_->local_)||std::ranges::any_of(context_->attached_,affects)
      ||std::ranges::any_of(context_->documentStyles_,affects))) {invalidateLayout();return;}
    for(auto* element=this;element;element=element->parent_)
      if(std::ranges::any_of(element->scoped_,affects)){invalidateLayout();return;}
    invalidatePaint();
  }

  detail::SelectorNode Element::selectorNode(bool siblings,bool structure,bool attributes,bool functional) const {
    const Element* previous=nullptr;
    detail::StructuralPosition position;
    if(siblings||structure) {
      if(auto* panel=dynamic_cast<const Panel*>(parent_)) {
        const auto& children=panel->children_;
        if(siblings) {
          auto found=std::ranges::find_if(children,[this](const auto& child){return child.get()==this;});
          if(found!=children.begin()&&found!=children.end())previous=std::prev(found)->get();
        }
        if(structure)position=detail::siblingPosition(children,
          [this](const auto& child){return child.get()==this;},
          [this](const auto& child){return child->widgetType()==type_;});
      } else if(structure&&!parent_)position={1,1,1,1};
      if(structure) {
        const auto* panel=dynamic_cast<const Panel*>(this);
        position.empty=(!panel||panel->children_.empty())&&(!detail::structuralText(type_)||text_.empty())
          &&(!richText_||richText_->nodes().empty());
      }
    }
    detail::SelectorNode result{.type=type_,.id=id_,.classes=classes_,.parent=parent_,
      .previousSibling=previous,.root=context_&&context_->root_.get()==this,.state=cssSelectorState(),.structure=position,
      .attributes=attributes?detail::widgetSelectorAttributes(type_,id_,classes_,formName_,direction_,enabled_,visible_,checked(),type_==Type::Dialog?visible_:disclosureOpen_,dataAttributes_,language_):detail::SelectorAttributes{},
      .defaultLanguage=context_?context_->language():std::string{},
      .defaultDirection=context_?context_->direction():Direction::LeftToRight};
    if(attributes&&(type_==Type::TextInput||type_==Type::TextArea)) {
      if(result.state.required)result.attributes.emplace_back("required","");
      if(result.state.readOnly)result.attributes.emplace_back("readonly","");
    }
    if(attributes&&detail::autoTextDirection(type_)) {
      if(auto* input=dynamic_cast<const TextInput*>(this)) {
        if(!input->password())result.autoDirection=detail::firstStrongDirection(input->value());
      } else result.autoDirection=richText_?detail::firstStrongRichDirection(richText_->nodes()):detail::firstStrongDirection(text_);
    }
    if(functional) {
      if(auto* button=dynamic_cast<const Button*>(this))result.buttonRole=button->role();
      if(auto* radio=dynamic_cast<const RadioButton*>(this))result.radioGroup=radio->group();
    }
    if(functional)if(auto* panel=dynamic_cast<const Panel*>(this))
      for(const auto& child:panel->children_)result.children.push_back(child.get());
    return result;
  }

  void Context::cascade(const Element& target, Style& style, detail::RichCascade* rich, SizeReference containingBlock) const {
    if (target.type_ == Type::MenuBar) {
      return;
    }
    using Sheet = detail::Sheet;

    std::vector<const Element*> ancestors;
    for (auto e = &target; e; e = e->parent_) {
      ancestors.push_back(e);
    }
    const Element* scope = nullptr;
    const auto media=detail::ForcedPaletteAccess::media(this);
    if(!propertyRegistry_) {
      auto registry=std::make_shared<css::PropertyRegistry>();
      const bool hasRegistrations=(local_&&local_->hasRegistrations)||
        std::ranges::any_of(attached_,[](const auto& sheet){return sheet->hasRegistrations;})||
        std::ranges::any_of(documentStyles_,[](const auto& sheet){return sheet->hasRegistrations;});
      if(hasRegistrations) {
        detail::RegisteredCssReferences validation;
        validation.viewport={{1,1},{1,1},{1,1}};validation.colors.validation=true;
        auto compute=[&](const auto& property,std::string_view value,bool initial) {
          return detail::registeredPrimitiveValue(property,value,initial,{},validation);
        };
        auto append=[&](const auto& sheet){registry->append(*sheet->source.sheet,compute,media,sheet->supports);};
        if(local_)append(local_);
        for(const auto& sheet:attached_)append(sheet);
        for(const auto& sheet:documentStyles_)append(sheet);
      }
      propertyRegistry_=std::move(registry);
    }
    const auto retainedRegistry=propertyRegistry_;
    const auto& propertyRegistry=*retainedRegistry;
    const bool registered=!propertyRegistry.properties().empty();
    Computed computed;
    struct Match { const Sheet::Rule* rule; const ImageLookup* lookup; detail::ScopeMatchRank rank; css::LayerRank layer; };
    std::vector<Match> matches;
    std::array<std::vector<Match>,5> generatedMatches;
    for (auto e : ancestors | std::views::reverse) {
      if (e->scope_) scope = e;
      matches.clear();
      const auto state=e->cssSelectorState();
      const bool root=e==root_.get();
      css::LayerRegistry registry;
      auto collect = [&](const auto& sheet, const Element* boundary=nullptr) {
        auto ranks=detail::selectAuthorLayers(registry,*sheet->source.sheet,sheet->hasLayers,sheet->hasMedia,media,sheet->supports);
        for(auto& rule:sheet->rules) {
          auto layer=ranks.layer(rule.layerOrdinal);if(!layer)continue;
          if(rule.pseudo!=detail::PseudoElement::None&&(e!=&target||!detail::presentationHost(rule.pseudo,target.type_)))continue;
          const bool scoped=!rule.scopes.empty();
          std::optional<detail::ScopeMatchRank> rank;
          if(boundary||scoped||rule.requiresTree()) {
            rank=detail::matchScopedRule(rule,rule.scopes,e,detail::retainedSelectorLookup(
              [siblings=scoped||rule.hasSiblingCombinators(),structure=scoped||rule.hasStructuralTests(),attributes=scoped||rule.hasAttributeTests(),functional=scoped||rule.hasFunctionalTests()](detail::SelectorKey key) {
                return static_cast<const Element*>(key)->selectorNode(siblings,structure,attributes,functional);
              },(scoped||rule.hasFunctionalTests())?detail::RichProvider([](detail::SelectorKey key)->const core::RichText* {
                const auto& rich=static_cast<const Element*>(key)->richText();return rich?&*rich:nullptr;
              }):detail::RichProvider{},[this](detail::SelectorKey key)->detail::InlineInteractionState {
                const auto* element=static_cast<const Element*>(key);
                return {.focused=element->isFocused()&&element->hasInlineLinks()?element->focusedLink_+1:0,
                  .focusVisible=element->focusVisible(),.hoveredInline=key==cssHover_?cssHoverInline_:0,
                  .activeInline=key==cssActive_?cssActiveInline_:0};
              }),boundary);
          } else if(auto specificity=rule.matchingRank(e->type_,e->id_,e->classes_,root,state,boundary?e==boundary:root))
            rank=detail::ScopeMatchRank{*specificity};
          if(rank) {
            Match match{&rule,&sheet->lookup,*rank,std::move(*layer)};
            if(rule.pseudo==detail::PseudoElement::None)matches.push_back(std::move(match));
            else generatedMatches[detail::presentationIndex(rule.pseudo)].push_back(std::move(match));
          }
        }
      };
      if (local_) collect(local_);
      for (auto& sheet : attached_) collect(sheet);
      for (auto& sheet : documentStyles_) collect(sheet);
      if (scope) for (auto& sheet : scope->scoped_) collect(sheet,scope);
      std::ranges::stable_sort(matches, {}, &Match::rank);
      std::vector<Declaration> declarations;
      for (const auto& match : matches) {
        if (match.rule->raw) for (const auto& d : match.rule->declarations.children)
          declarations.push_back({.node=&d,.lookup=match.lookup,.layer=match.layer});
        else declarations.push_back({.staticStyle=&match.rule->style,.layer=match.layer});
      }
      if (e->inlineCss_) e->inlineCss_->append(declarations);
      const auto viewport=viewportMetrics().cssViewportReferences();
      std::vector<const Sheet*> metricSheets;
      if(local_)metricSheets.push_back(local_.get());
      for(const auto& sheet:attached_)metricSheets.push_back(sheet.get());
      for(const auto& sheet:documentStyles_)metricSheets.push_back(sheet.get());
      if(scope)for(const auto& sheet:scope->scoped_)metricSheets.push_back(sheet.get());
      computed = compute(computed,declarations,e->direction_,direction_,e->type_,
        theme_.resolve(e->type_,e->state()).font,e->font_,theme_.resolve(e->type_,e->state()).foreground,viewport,
        [this,metricSheets=std::move(metricSheets),media,explicitFont=bool(e->font_)](text::FontDescriptor font) {
          if(!explicitFont)font.family=FontCascade(metricSheets,media).resolve(font.family,font.bold,font.italic);
          return detail::cssFontMetrics(text_.fontMetrics(font),font.size);
        },[this](detail::SystemColor role,std::optional<detail::ColorScheme> scheme) {
          if(auto palette=detail::ForcedPaletteAccess::palette(this))return *palette->get(role);
          return systemColorForTheme(theme_,activeTheme_.get(),role,scheme);
        },detail::ForcedPaletteAccess::preferredDark(this),[this,e](std::optional<detail::ColorScheme> scheme) {
          if(activeTheme_&&scheme)if(auto dark=scheme->usedDark(detail::ForcedPaletteAccess::preferredDark(this));dark)
            if(auto tokens=activeTheme_->tokens(*dark))
              return Theme::fromTokens(*tokens).resolve(e->type_,e->state()).foreground;
          return theme_.resolve(e->type_,e->state()).foreground;
        },registered?&propertyRegistry.properties():nullptr);
      if(!computed.style.foreground&&computed.style.colorScheme&&activeTheme_) {
        const bool preferred=detail::ForcedPaletteAccess::preferredDark(this);
        if(auto used=computed.style.colorScheme->usedDark(preferred);used&&*used!=bool(theme_.palette&&theme_.palette->dark))
          if(auto tokens=activeTheme_->tokens(*used)) {
            computed.effectiveForeground=Theme::fromTokens(*tokens).resolve(e->type_,e->state()).foreground;
            computed.effectiveForegroundValue=detail::computedSrgb(computed.effectiveForeground);
            computed.style.resolveContextColors(computed.effectiveForegroundValue);
          }
      }
    }
    if (rich) {
      rich->properties = std::move(computed.variables);
      rich->registrations = propertyRegistry.properties();
      rich->paragraph = computed.style;
      rich->authorForeground=computed.effectiveForeground;
      auto authorTheme=theme_;
      if(activeTheme_&&computed.style.colorScheme)
        if(auto dark=computed.style.colorScheme->usedDark(detail::ForcedPaletteAccess::preferredDark(this));dark)
          if(auto tokens=activeTheme_->tokens(*dark))authorTheme=Theme::fromTokens(*tokens);
      auto authorSurface=authorTheme.resolve(target.type_,target.state()).background;
      if(&target==root_.get()&&isSemanticContainer(target.type_)&&authorTheme.palette)
        authorSurface=authorTheme.palette->surface;
      rich->authorBackground=target.background_.value_or(computed.style.background.value_or(authorSurface));
      if(computed.style.backgroundCurrentColor&&!target.background_)rich->authorBackground=rich->authorForeground;
      rich->rootFont = computed.rootFont;
      rich->rootMetric=computed.rootMetric;
      rich->rootLineMetric=computed.rootLineMetric;
      if (local_) rich->sheets.push_back(local_);
      rich->sheets.insert(rich->sheets.end(), attached_.begin(), attached_.end());
      rich->sheets.insert(rich->sheets.end(), documentStyles_.begin(), documentStyles_.end());
      rich->scope=scope;
      rich->globalSheets=rich->sheets.size();
      if (scope) rich->sheets.insert(rich->sheets.end(), scope->scoped_.begin(), scope->scoped_.end());
      return; // the caller already resolved the widget's surface/image
    }
    // Choose a matching variant when the application supplied an adaptive
    // token theme. Legacy SDL themes have only their authored/default
    // palette: do not substitute a different design or recolor CSS surfaces.
    if(computed.style.colorScheme&&activeTheme_) {
      const bool preferred=detail::ForcedPaletteAccess::preferredDark(this);
      if(auto used=computed.style.colorScheme->usedDark(preferred);used&&*used!=bool(theme_.palette&&theme_.palette->dark)) {
        if(auto tokens=activeTheme_->tokens(*used)) {
          auto next=Theme::fromTokens(*tokens).resolve(target.type_,target.state());
          next.margin=next.margin.value_or(target.box_.margin);
          next.direction=style.direction;
          if(&target==root_.get()&&isSemanticContainer(target.type_))next.background=tokens->surface;
          style=std::move(next);
        }
      }
    }
    const auto initialForeground=style.foreground;
    const auto resolveSystem=systemResolver(this,computed.style.colorScheme);
    detail::FontLengthReferences pseudoFonts{computed.effectiveFont,computed.rootFont,computed.effectiveFont,
      viewportMetrics().cssViewportReferences(),computed.metric,computed.rootMetric,computed.metric,
      computed.lineMetric,computed.rootLineMetric,computed.lineMetric};
    const bool preferredDark=detail::ForcedPaletteAccess::preferredDark(this);
    pseudoFonts.darkScheme=computed.style.colorScheme?
      computed.style.colorScheme->usedDark(preferredDark).value_or(preferredDark):preferredDark;
    computed.style.apply(style,containingBlock);
    for(size_t i=0;i<generatedMatches.size();++i) {
      auto& rules=generatedMatches[i];
      if(rules.empty())continue;
      std::ranges::stable_sort(rules,{},&Match::rank);
      std::vector<detail::RankedCssNode> ranked;
      for(const auto& match:rules)
        for(const auto& declaration:match.rule->declarations.children)ranked.push_back({&declaration,match.layer});
      detail::orderAuthorDeclarations(ranked);
      const auto& declarations=ranked;
      if(i==2) {
        const auto color=detail::resolvePseudoColor(declarations,computed.variables,viewportMetrics().cssViewportReferences(),initialForeground,resolveSystem,pseudoFonts,computed.effectiveForegroundValue,propertyRegistry.properties());
        style.placeholderForcedColorAdjust=color.adjustment;
        if(color.specified) {
          style.placeholder=color.color.value_or(style.foreground);
          style.placeholderComputedSystem=color.role;
          style.placeholderPseudoInherits=color.inherits;
          computed.style.placeholderValue=color.colorValue?color.colorValue:computed.effectiveForegroundValue;
        }
      } else if(i==3) {
        const auto color=detail::resolvePseudoColor(declarations,computed.variables,viewportMetrics().cssViewportReferences(),initialForeground,resolveSystem,pseudoFonts,computed.effectiveForegroundValue,propertyRegistry.properties());
        if(color.specified) {
          style.markerColor=color.color;
          style.markerComputedSystem=color.role;
          computed.style.markerColorValue=color.colorValue?color.colorValue:computed.effectiveForegroundValue;
        }
      } else if(i==4) {
        detail::BasicCssStyle origin;
        origin.foreground=style.foreground;origin.background=style.background;
        origin.foregroundValue=computed.effectiveForegroundValue;
        origin.backgroundValue=computed.style.backgroundValue?computed.style.backgroundValue:detail::computedSrgb(origin.background);
        origin.backgroundExpression=computed.style.backgroundExpression;
        origin.backgroundCurrentColor=computed.style.backgroundCurrentColor;
        origin.foregroundComputedSystem=computed.style.foregroundComputedSystem;
        origin.backgroundComputedSystem=computed.style.backgroundComputedSystem;
        const auto backdrop=detail::resolveBackdropColor(declarations,computed.variables,origin,viewportMetrics().cssViewportReferences(),initialForeground,resolveSystem,pseudoFonts,propertyRegistry.properties());
        style.backdropColor=backdrop.color;style.backdropPresentation=backdrop;
        computed.style.backdropColorValue=backdrop.colorValue;
      } else {
        // Use computed CSS values and actual native theme fallbacks. Do not
        // read laid-out bounds: an automatic width must remain automatic.
        detail::BasicCssStyle origin;
        origin.foreground=style.foreground;
        origin.background=style.background;
        origin.foregroundValue=computed.effectiveForegroundValue;
        origin.backgroundValue=computed.style.backgroundValue?computed.style.backgroundValue:detail::computedSrgb(origin.background);
        origin.backgroundExpression=computed.style.backgroundExpression;
        origin.backgroundCurrentColor=computed.style.backgroundCurrentColor;
        origin.foregroundComputedSystem=computed.style.foregroundComputedSystem;
        origin.backgroundComputedSystem=computed.style.backgroundComputedSystem;
        origin.padding=style.padding;origin.paddingSet.fill(true);
        origin.width=style.width;origin.height=style.height;
        origin.minWidth=style.minWidth;origin.maxWidth=style.maxWidth;
        origin.minHeight=style.minHeight;origin.maxHeight=style.maxHeight;
        origin.percentages=style.percentages;
        origin.spacingPercentages=style.spacingPercentages;
        origin.direction=style.direction;
        origin.frame.radiusAxes=style.frame.radiusAxes;
        for(size_t corner=0;corner<4;++corner)
          origin.frame.corners[corner]=style.frame.corners[corner].value_or(style.radius);
        style.generatedText[i]=detail::resolveGeneratedText(declarations,computed.variables,origin,
          pseudoFonts,initialForeground,resolveSystem,propertyRegistry.properties());
      }
    }
    if (computed.image) {
      auto& image = *computed.image;
      auto& declaration = *image.declaration.node;
      auto& value = image.value;
      auto lookup = image.declaration.lookup;
      if ((!lookup || !*lookup) && !images_) {
        if (!image.deferred) throw std::logic_error("Bind a resource loader for background-image");
        target.image_.reset();
        target.imageRevision_ = 0;
      } else if (target.imageRevision_ != revision_ || target.imageBase_ != declaration.sourceUri
        || target.imageValue_ != value) {
        target.image_ = lookup && *lookup ? (*lookup)(value) : images_(declaration,value);
        target.imageRevision_ = revision_;
        target.imageBase_ = declaration.sourceUri;
        target.imageValue_ = value;
      }
      style.backgroundImage = target.image_;
    } else {
      target.image_.reset();
      target.imageRevision_ = 0;
    }
    if (target.font_) {
      return;
    }
    std::vector<const Sheet*> fontSheets;
    if(local_)fontSheets.push_back(local_.get());
    for(const auto& sheet:attached_)fontSheets.push_back(sheet.get());
    for(const auto& sheet:documentStyles_)fontSheets.push_back(sheet.get());
    if(scope)for(const auto& sheet:scope->scoped_)fontSheets.push_back(sheet.get());
    style.font.family=FontCascade(fontSheets,media).resolve(style.font.family,style.font.bold,style.font.italic);
  }

  bool Context::pointerAffectsStyle(const Element* previous,const Element* target) const {
    auto has=[](const auto& sheet) {
      return std::ranges::any_of(sheet->rules,[](const auto& rule){return !rule.scopes.empty()||rule.hasPointerStatePseudo();});
    };
    if((local_&&has(local_))||std::ranges::any_of(attached_,has)||std::ranges::any_of(documentStyles_,has))return true;
    // Scoped sheets only evaluate within their retained scope, including
    // relative selector arms. The affected scope must own one of the targets.
    for(const auto* owner:{previous,target})
      for(auto* p=owner;p;p=p->parent_)
        if(std::ranges::any_of(p->scoped_,has))return true;
    return false;
  }

  bool Context::focusAffectsLayout(const Element* e) const {
    if (!e) {
      return false;
    }
    auto affects = [](auto& sheet) {
      for (auto& rule : sheet->rules) {
        auto& s = rule.style;
        if (!rule.scopes.empty() || (rule.hasFocusStatePseudo()
          && (rule.dynamic || s.padding || s.margin || s.backgroundCurrentColor || s.foregroundCurrentColor || s.backgroundSystem || s.foregroundSystem || s.placeholderSystem || s.placeholderFromText || s.widthSet || s.heightSet || s.width || s.height || s.minWidth || s.maxWidth || s.minHeight || s.maxHeight || s.alignSelfSet || s.alignSelf || s.gap || s.scrollX || s.scrollY || s.scrollbarWidth || s.scrollbarSize || s.fontSize
            || s.bold || s.italic || s.family || s.listStyleType
            || std::ranges::any_of(s.frame.sides, [](const detail::Line& line) {
                 return line.width || line.style;
               })))) {
          return true;
        }
      }
      return false;
    };
    if ((local_ && affects(local_)) || std::ranges::any_of(attached_, affects) || std::ranges::any_of(documentStyles_, affects)) {
      return true;
    }
    for (; e; e = e->parent_) {
      if (std::ranges::any_of(e->scoped_, affects)) {
        return true;
      }
    }
    return false;
  }
  std::vector<core::RichText::Run> Element::styledRichRuns(const Style& style) const {
    detail::RichCascade rich;
    if (context_) {
      auto unused = style;
      context_->cascade(*this, unused, &rich);
    } else {
      std::vector<const Element*> ancestors;
      for (auto e = this; e; e = e->parent_) ancestors.push_back(e);
      Computed computed;
      for (auto e : ancestors | std::views::reverse) {
        std::vector<Declaration> declarations;
        if (e->inlineCss_) e->inlineCss_->append(declarations);
        computed = compute(computed, declarations, e->direction_, style.direction, e->type_,
          Theme{}.resolve(e->type_,e->state()).font,e->font_,Theme{}.resolve(e->type_,e->state()).foreground);
      }
      rich.properties = std::move(computed.variables);
      rich.paragraph = computed.style;
      rich.rootFont = computed.rootFont;
      rich.rootMetric=computed.rootMetric;
      rich.rootLineMetric=computed.rootLineMetric;
    }
    auto lookup=detail::richSelectorLookup(*richText_,this,[](detail::SelectorKey key) {
      return static_cast<const Element*>(key)->selectorNode();
    },[](detail::SelectorKey key)->const core::RichText*{
      const auto& rich=static_cast<const Element*>(key)->richText();return rich?&*rich:nullptr;
    },[](detail::SelectorKey key)->detail::InlineInteractionState {
      const auto* element=static_cast<const Element*>(key);
      if(auto* ctx=element->context_)
        return {.focused=element->isFocused()&&element->hasInlineLinks()?element->focusedLink_+1:0,
          .focusVisible=element->focusVisible(),.hoveredInline=key==ctx->cssHover_?ctx->cssHoverInline_:0,
          .activeInline=key==ctx->cssActive_?ctx->cssActiveInline_:0};
      return {};
    });
    const auto media=detail::ForcedPaletteAccess::media(context_);
    css::LayerRegistry richRegistry;
    std::vector<detail::ActiveAuthorLayers> richRanks;
    for(const auto& sheet:rich.sheets)
      richRanks.push_back(detail::selectAuthorLayers(richRegistry,*sheet->source.sheet,sheet->hasLayers,sheet->hasMedia,media,sheet->supports));
    auto collect = [sheets=rich.sheets,ranks=std::move(richRanks),lookup=std::move(lookup),scope=rich.scope,
                    globalSheets=rich.globalSheets](const core::RichText::Node& node) {
      struct RichMatch { detail::ScopeMatchRank rank; const detail::Sheet::Rule* rule; css::LayerRank layer; };
      std::vector<RichMatch> matched;
      for(size_t i=0;i<sheets.size();++i)
        for(const auto& rule:sheets[i]->rules)
          if(rule.pseudo==detail::PseudoElement::None)if(auto layer=ranks[i].layer(rule.layerOrdinal))
            if(auto rank=detail::matchScopedRule(rule,rule.scopes,&node,lookup,i<globalSheets?nullptr:scope))
              matched.push_back({*rank,&rule,std::move(*layer)});
      std::ranges::stable_sort(matched, {}, &RichMatch::rank);
      std::vector<detail::RankedCssNode> declarations;
      for (const auto& match : matched)
        for (const auto& d : match.rule->declarations.children) declarations.push_back({&d,match.layer});
      detail::orderAuthorDeclarations(declarations);
      return declarations;
    };
    // Keep the authored family alias until each run has resolved its own
    // semantic weight/style; a physical regular face name cannot select
    // the authored family's separately registered bold or italic face.
    const auto family=font_?style.font.family:rich.paragraph.family.value_or(style.font.family);
    detail::RichFontBase base{style.font.size, style.font.bold, style.font.italic, family,
      std::nullopt, rich.paragraph.underline.value_or(false), rich.paragraph.strike.value_or(false), rich.rootFont};
    base.effectiveForeground=style.foreground;
    base.initialForeground=(context_?context_->theme():Theme{}).resolve(type_,state()).foreground;
    base.background=style.background;
    base.foregroundValue=rich.paragraph.foregroundValue?rich.paragraph.foregroundValue:detail::computedSrgb(base.effectiveForeground);
    base.backgroundValue=rich.paragraph.backgroundValue?rich.paragraph.backgroundValue:detail::computedSrgb(base.background);
    base.backgroundExpression=rich.paragraph.backgroundExpression;
    base.backgroundCurrentColor=style.backgroundCurrentColor;
    base.systemColors=systemResolver(context_,rich.paragraph.colorScheme);
    base.colorScheme=rich.paragraph.colorScheme;
    base.forcedColorAdjust=rich.paragraph.forcedColorAdjust;
    if(auto palette=detail::ForcedPaletteAccess::palette(context_)) {
      base.forcedPalette=palette;
      base.effectiveForeground=rich.authorForeground.value_or(style.foreground);
      base.background=rich.authorBackground.value_or(style.background);
      base.foregroundValue=rich.paragraph.foregroundValue?rich.paragraph.foregroundValue:detail::computedSrgb(base.effectiveForeground);
      base.backgroundValue=rich.paragraph.backgroundValue?rich.paragraph.backgroundValue:detail::computedSrgb(base.background);
      base.foregroundRole=rich.paragraph.foregroundComputedSystem;
      base.backgroundRole=rich.paragraph.backgroundComputedSystem;
      base.hostUsedInk=detail::ForcedPaintColor{style.foreground,style.forcedUsedInkRole};
      if(type_==Type::Button||type_==Type::Summary)base.hostInkKind=detail::ForcedInkKind::Button;
      if(state().disabled)base.hostInkKind=detail::ForcedInkKind::Disabled;
    }
    base.preferredDark=detail::ForcedPaletteAccess::preferredDark(context_);
    base.systemColorsForScheme=[context=context_](detail::SystemColor role,std::optional<detail::ColorScheme> scheme) {
      if(auto palette=detail::ForcedPaletteAccess::palette(context))return *palette->get(role);
      return context?systemColorForTheme(context->theme(),context->activeTheme().get(),role,scheme):
        systemColorForTheme(Theme{},nullptr,role,scheme);
    };
    if(context_)base.viewport=context_->viewportMetrics().cssViewportReferences();
    base.rootMetric=rich.rootMetric;
    base.rootLine=rich.rootLineMetric;base.lineHeight=style.font.lineHeight;
    std::vector<const detail::Sheet*> fontSheets;
    for(const auto& sheet:rich.sheets)fontSheets.push_back(sheet.get());
    const FontCascade fonts(fontSheets,media);
    base.measure=[this,&fonts](text::FontDescriptor font) {
      if(!context_)return standaloneMetrics(font);
      font.family=fonts.resolve(font.family,font.bold,font.italic);
      return detail::cssFontMetrics(context_->text_.fontMetrics(font),font.size);
    };
    core::InlineStyle initial;
    initial.underline = base.underline;
    initial.strike = base.strike;
    auto runs = richText_->runs(true, detail::richCssResolver(base, std::move(rich.properties), std::move(collect), {}, std::move(rich.registrations)), initial);
    // Resolve packaged font faces only after author family inheritance and
    // semantic weight/style have been computed for every run.
    auto applyFonts = [&](auto&& self, std::vector<core::RichText::Run>& row) -> void {
      for (auto& run : row) {
        if (run.style.family)run.style.family=fonts.resolve(*run.style.family,
            run.style.boldOverride.value_or(run.style.bold || base.bold),
            run.style.italicOverride.value_or(run.style.italic || base.italic));
        if (run.ruby) {
          auto ruby = std::make_shared<core::RichText::RubyRun>(*run.ruby);
          self(self, ruby->base);
          self(self, ruby->annotation);
          run.ruby = std::move(ruby);
        }
      }
    };
    applyFonts(applyFonts, runs);
    return detail::decorateRichRuns(std::move(runs),style.generatedText,initial);
  }

}  // namespace ladybyte::ui
