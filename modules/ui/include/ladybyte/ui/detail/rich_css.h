#pragma once
#include <ladybyte/core/rich_text.h>
#include <ladybyte/css.h>
#include <ladybyte/css/detail/color.h>
#include <ladybyte/ui/detail/css_values.h>
#include <ladybyte/ui/detail/forced_colors.h>
#include <ladybyte/ui/detail/layer_cascade.h>
#include <ladybyte/ui/detail/registered_css.h>
#include <ladybyte/ui/document.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <sstream>

namespace ladybyte::ui::detail {
  /// Only paint and text properties are meaningful to retained inline runs.
  inline bool supportsRichDeclaration(std::string_view key) {
    return key == "color" || key == "background-color" || key == "color-scheme" || key == "forced-color-adjust" || key == "font-family"
      || key == "line-height" || key == "font-size" || key == "font-weight" || key == "font-style"
      || key == "text-decoration" || key == "text-decoration-line";
  }

  /// Parse the same declaration grammar as widget style= (no resources).
  inline std::vector<css::Node> parseRichDeclarations(std::string_view source) {
    document::validateRuntimeStyle(source,false);
    auto parsed = css::parse("*{" + std::string(source) + "}");
    if (!parsed) throw std::invalid_argument(parsed.error().message);
    if (parsed->rules.size() != 1 || parsed->rules[0].kind != css::NodeKind::StyleRule
        || parsed->rules[0].name != "*") throw std::invalid_argument("Expected inline declarations");
    for (const auto& d : parsed->rules[0].children) {
      if (d.kind != css::NodeKind::Declaration)
        throw std::invalid_argument("Expected inline declarations");
      if (css::customPropertyName(d.name)) {
        if (!css::validSubstitutionSyntax(d.value)) throw std::invalid_argument("Invalid inline custom property");
        continue;
      }
      if (!supportsRichDeclaration(d.name))
        throw std::invalid_argument("Unsupported rich inline declaration: " + d.name);
      if (css::hasSubstitution(d.value)) {
        if (!css::validSubstitutionSyntax(d.value)) throw std::invalid_argument("Invalid inline var()/env()");
      } else if (!cssWideValue(d.value) && !layerRollbackKeyword(d.value)) {
        BasicCssStyle probe;
        if (!applyBasicDeclaration(probe, d, validationFontLengths)) throw std::invalid_argument("Invalid rich inline declaration: " + d.name);
      }
    }
    return std::move(parsed->rules[0].children);
  }
  inline void validateRichStyles(const core::RichText& rich) {
    auto visit = [&](auto&& self, const std::vector<core::RichText::Node>& nodes) -> void {
      for (const auto& node : nodes) {
        if (auto css = node.attribute("style"); !css.empty()) (void)parseRichDeclarations(css);
        self(self, node.children);
      }
    };
    visit(visit, rich.nodes());
  }
  inline std::vector<std::string> richClasses(const core::RichText::Node& node) {
    std::istringstream input{std::string(node.attribute("class"))};
    std::vector<std::string> result;
    for (std::string value; input >> value;) result.push_back(std::move(value));
    return result;
  }

  // Ignore independent direction isolates and ruby annotations when detecting
  // a text host's direction. They can still resolve their own inline selectors.
  inline std::optional<Direction> firstStrongRichDirection(const std::vector<core::RichText::Node>& nodes) {
    for(const auto& item:nodes) {
      if(item.tag==core::InlineTag::Bdi||item.tag==core::InlineTag::Bdo||
        item.tag==core::InlineTag::Rt||item.tag==core::InlineTag::Rp||!item.attribute("dir").empty())continue;
      auto direction=item.tag==core::InlineTag::Text?firstStrongDirection(item.text):firstStrongRichDirection(item.children);
      if(direction)return direction;
    }
    return {};
  }

  // The actual retained phrasing tree, excluding plain text nodes from
  // sibling combinators. Borrowed identities are valid during one lookup.
  using RichProvider = std::function<const core::RichText*(SelectorKey)>;
  struct InlineInteractionState {
    std::size_t hovered{},active{},focused{}; // one-based A ordinal (native link controls)
    bool focusVisible{};
    std::size_t hoveredInline{},activeInline{}; // one-based authored inline preorder ordinal
  };
  using RichInteractionProvider=std::function<InlineInteractionState(SelectorKey)>;
  inline SelectorLookup retainedSelectorLookup(SelectorLookup widgetLookup, RichProvider richProvider={},
      RichInteractionProvider interactionProvider={}) {
    if(!richProvider)return widgetLookup;
    return [nodes=std::map<SelectorKey,SelectorNode,std::less<SelectorKey>>{},
            widgetLookup=std::move(widgetLookup),richProvider=std::move(richProvider),interactionProvider=std::move(interactionProvider)](SelectorKey key) mutable {
      if(auto found=nodes.find(key);found!=nodes.end())return found->second;
      auto value=widgetLookup(key);
      if(richProvider)if(const auto* rich=richProvider(key)) {
        const auto interaction=interactionProvider?interactionProvider(key):InlineInteractionState{};
        std::size_t ordinal=0,inlineOrdinal=0;
        auto visit=[&](auto&& self,const auto& items,SelectorKey parent,
                       std::vector<SelectorKey>& children)->void {
          SelectorKey previous=nullptr;
          std::map<core::InlineTag,size_t> totals,seen;
          size_t count=0,index=0;
          for(const auto& item:items)if(item.tag!=core::InlineTag::Text) {
            ++totals[item.tag];++count;
          }
          for(const auto& item:items) {
            if(item.tag==core::InlineTag::Text)continue;
            const auto inlineIndex=++inlineOrdinal;
            const auto typed=++seen[item.tag];++index;
            const bool empty=std::ranges::none_of(item.children,[](const auto& child){
              return child.tag!=core::InlineTag::Text||!child.text.empty();});
            SelectorNode inlineNode{.inlineTag=item.tag,.id=item.attribute("id"),
              .classes=richClasses(item),.parent=parent,.previousSibling=previous,
              .structure={index,count-index+1,typed,totals[item.tag]-typed+1,empty},.attributes=item.attributes, .autoDirection=item.tag==core::InlineTag::Bdi?firstStrongRichDirection(item.children):std::nullopt};
            inlineNode.state.cssHovered=inlineIndex==interaction.hoveredInline;
            inlineNode.state.cssActive=inlineIndex==interaction.activeInline;
            if(item.tag==core::InlineTag::A) {
              ++ordinal;
              inlineNode.state.cssHovered|=ordinal==interaction.hovered;
              inlineNode.state.cssActive|=ordinal==interaction.active;
              inlineNode.state.focused=ordinal==interaction.focused;
              inlineNode.state.focusVisible=inlineNode.state.focused&&interaction.focusVisible;
              inlineNode.state.focusWithin=inlineNode.state.focused;
            }
            self(self,item.children,&item,inlineNode.children);
            // Pointer designation and focus-within include containing
            // inline nodes; focus itself belongs only to the anchor.
            for(auto child:inlineNode.children) {
              const auto& state=nodes.at(child).state;
              inlineNode.state.cssHovered|=state.cssHovered;
              inlineNode.state.cssActive|=state.cssActive;
              inlineNode.state.focusWithin|=state.focusWithin;
            }
            nodes.emplace(&item,std::move(inlineNode));
            children.push_back(&item);
            previous=&item;
          }
        };
        visit(visit,rich->nodes(),key,value.children);
      }
      nodes.emplace(key,value);
      return value;
    };
  }
  inline SelectorLookup richSelectorLookup(const core::RichText& rich,
      SelectorKey host,SelectorLookup widgetLookup,RichProvider provider={},RichInteractionProvider interactionProvider={}) {
    auto lookup=retainedSelectorLookup(std::move(widgetLookup),
      [host,&rich,provider=std::move(provider)](SelectorKey key)->const core::RichText*{
        return key==host?&rich:provider?provider(key):nullptr;
      }, std::move(interactionProvider));
    // The rich resolver's first requested key is an inline node.
    lookup(host);
    return lookup;
  }

  inline core::InlineColor inlineColor(Color color) { return {color.red, color.green, color.blue, color.alpha}; }
  inline Color graphicsColor(core::InlineColor color) { return {color.red, color.green, color.blue, color.alpha}; }

  struct RichFontBase {
    float size{14.f};
    bool bold{}, italic{};
    std::optional<std::string> family;
    std::optional<core::InlineColor> foreground;
    bool underline{}, strike{};
    std::optional<float> rootSize;
    ViewportUnitReferences viewport;
    FontMetricProvider rootMetric;
    LineMetricProvider rootLine;
    std::optional<text::LineHeight> lineHeight;
    std::function<FontMetricReferences(text::FontDescriptor)> measure;
    // The host color supplies currentcolor without turning untouched
    // attributed runs into explicit foreground overrides.
    std::optional<Color> effectiveForeground, initialForeground, background;
    bool backgroundCurrentColor{};
    SystemColorResolver systemColors;
    std::optional<ColorScheme> colorScheme;
    bool preferredDark{};
    std::function<std::optional<Color>(SystemColor,std::optional<ColorScheme>)> systemColorsForScheme;
    std::optional<ComputedColor> foregroundValue,backgroundValue;
    RetainedColor backgroundExpression;
    std::optional<ForcedColorAdjust> forcedColorAdjust;
    // Internal native used-paint projection; absent for author/inactive
    // resolvers. The pointer is valid for this run flattening.
    const ForcedPalette* forcedPalette{};
    ForcedInkKind hostInkKind{ForcedInkKind::Canvas};
    std::optional<ForcedPaintColor> hostUsedInk;
    std::optional<SystemColor> foregroundRole,backgroundRole;
  };

  // Keep the computed author background distinct from the flattened
  // background of a glyph, which can include an ancestor's paint.
  struct RichComputedColors {
    std::optional<ComputedColor> foreground,background;
    std::optional<Color> backgroundPaint;
    bool backgroundCurrentColor{};
    RetainedColor backgroundExpression;
    std::optional<ForcedColorAdjust> forcedColorAdjust;
    std::optional<Color> authorForegroundPaint;
    std::optional<SystemColor> foregroundRole,backgroundRole;
    std::optional<ForcedPaintColor> usedInk;
  };
  using RichColorStates=std::map<const core::RichText::Node*,RichComputedColors>;
  using CollectRichDeclarations = std::function<std::vector<RankedCssNode>(const core::RichText::Node&)>;

  /// Same selector rank/custom-property cascade as widgets, then project only
  /// declarations capable of changing the native attributed text runs.
  inline core::RichText::Resolver richCssResolver(RichFontBase base,
      css::CustomProperties properties, CollectRichDeclarations collect = {},
      std::shared_ptr<RichColorStates> colors = {}, css::RegisteredProperties registrations = {}) {
    if(!base.foregroundValue)base.foregroundValue=computedSrgb(base.effectiveForeground?
      base.effectiveForeground:base.foreground?std::optional(graphicsColor(*base.foreground)):std::nullopt);
    if(!base.backgroundValue)base.backgroundValue=computedSrgb(base.background);
    if(!colors)colors=std::make_shared<RichColorStates>();
    return [base=std::move(base), properties=std::move(properties), collect=std::move(collect),
            inheritedVariables=std::map<const core::RichText::Node*, css::CustomProperties>{},
            colors=std::move(colors), registrations=std::move(registrations),
            computedSchemes=std::map<const core::RichText::Node*,std::optional<ColorScheme>>{}]
      (const core::RichText::Node& node, const core::RichText::Node* ancestor,
        const core::InlineStyle& inherited, const core::InlineStyle& semantic) mutable {
      auto local = node.attribute("style").empty() ? std::vector<css::Node>{} : parseRichDeclarations(node.attribute("style"));
      auto matches = collect ? collect(node) : std::vector<RankedCssNode>{};
      for (const auto& d : local) matches.push_back({&d,{},true});
      orderAuthorDeclarations(matches);
      const auto& parentVariables = ancestor ? inheritedVariables.at(ancestor) : properties;
      const auto environment=cssEnvironment(base.viewport);

      BasicCssStyle parent, next;
      parent.colorScheme=ancestor?computedSchemes.at(ancestor):base.colorScheme;
      auto color = inherited.foreground ? inherited.foreground : base.foreground;
      if (color) parent.foreground = graphicsColor(*color);
      // Author inheritance uses the parent's computed background token,
      // not the already-flattened paint of an ancestor behind this run.
      const auto parentColors=ancestor?colors->at(ancestor):RichComputedColors{
        base.foregroundValue,base.backgroundValue,base.background,base.backgroundCurrentColor,base.backgroundExpression,base.forcedColorAdjust,
        base.effectiveForeground,base.foregroundRole,base.backgroundRole,base.hostUsedInk};
      if(base.forcedPalette)parent.foreground=parentColors.authorForegroundPaint;
      parent.foregroundComputedSystem=parentColors.foregroundRole;
      parent.backgroundComputedSystem=parentColors.backgroundRole;
      parent.foregroundInherits=true;
      parent.forcedColorAdjust=parentColors.forcedColorAdjust;
      parent.foregroundValue=parentColors.foreground?parentColors.foreground:computedSrgb(parent.foreground);
      parent.background=parentColors.backgroundPaint;
      parent.backgroundValue=parentColors.background;
      parent.backgroundCurrentColor=parentColors.backgroundCurrentColor;
      parent.backgroundExpression=parentColors.backgroundExpression;
      parent.bold = inherited.boldOverride.value_or(inherited.bold || base.bold);
      parent.italic = inherited.italicOverride.value_or(inherited.italic || base.italic);
      parent.family = inherited.family ? inherited.family
        : inherited.monospace ? std::optional<std::string>("monospace") : base.family;
      parent.fontSize = inherited.fontSize.value_or(inherited.scale * base.size);
      parent.underline = inherited.underline || base.underline;
      parent.strike = inherited.strike || base.strike;
      parent.lineHeight = inherited.lineHeight ? inherited.lineHeight : base.lineHeight;
      next = parent;
      // Background is not inherited automatically. Descendant glyphs
      // still paint over the ancestor's resolved background below.
      next.background.reset();
      next.backgroundValue.reset();
      next.backgroundComputedSystem.reset();
      next.backgroundExpression={};
      next.backgroundCurrentColor=false;
      next.fontSize = semantic.fontSize.value_or(semantic.scale * base.size);
      next.underline = semantic.underline || base.underline;
      next.strike = semantic.strike || base.strike;
      switch (node.tag) {
        case core::InlineTag::Strong: case core::InlineTag::B: next.bold = true; break;
        case core::InlineTag::Em: case core::InlineTag::I: case core::InlineTag::Cite:
        case core::InlineTag::Dfn: case core::InlineTag::Var: next.italic = true; break;
        case core::InlineTag::Code: case core::InlineTag::Kbd: case core::InlineTag::Samp:
          next.family = "monospace"; break;
        case core::InlineTag::Mark:
          next.foreground=Color{0,0,0};next.foregroundValue=computedSrgb(next.foreground);
          next.foregroundComputedSystem.reset();next.foregroundInherits=false;
          next.background=Color{255,255,0};next.backgroundValue=computedSrgb(next.background);break;
        case core::InlineTag::A:
          if(base.forcedPalette) {next.foregroundInherits=false;next.foregroundComputedSystem.reset();}
          break;
        default: break;
      }
      // Preserve defaults added by future phrasing nodes (e.g. hyperlink).
      if (!inherited.bold && semantic.bold) next.bold = true;
      if (!inherited.italic && semantic.italic) next.italic = true;
      if (semantic.foreground != inherited.foreground && semantic.foreground) {
        next.foreground=graphicsColor(*semantic.foreground);next.foregroundValue=computedSrgb(next.foreground);
        next.foregroundComputedSystem.reset();next.foregroundInherits=false;
      }
      if (semantic.background != inherited.background && semantic.background) {
        next.background=graphicsColor(*semantic.background);next.backgroundValue=computedSrgb(next.background);
      }
      const auto parentMetric=lazyFontMetrics([&base,parent] {
        text::FontDescriptor descriptor{parent.family.value_or(""),parent.fontSize.value_or(base.size),
          parent.bold.value_or(false),parent.italic.value_or(false)};
        return base.measure&&descriptor.size>0?base.measure(descriptor):cssFontMetrics({},descriptor.size);
      });
      const auto parentLine=lazyLineMetric(parent.lineHeight,parent.fontSize,parentMetric);
      const auto authorBase = next;
      std::optional<RegisteredTypographyResult> typed;
      css::CustomProperties variables;
      if(registrations.empty())variables=computeLayerVariables(matches,parentVariables,environment);
      else {
        const auto measure=base.measure;
        RegisteredTypographyInput input{.origin=authorBase,.inherited=parent,.parent=parent,
          .defaultFont=authorBase.fontSize.value_or(base.size),.parentFont=parent.fontSize.value_or(base.size),
          .rootFont=base.rootSize.value_or(base.size),.defaultLine=parent.lineHeight,.viewport=base.viewport,
          .parentMetrics=parentMetric,.rootMetrics=base.rootMetric,.parentLine=parentLine,.rootLine=base.rootLine,
          .measure=[measure](const BasicCssStyle& face,float size) {
            text::FontDescriptor descriptor{face.family.value_or(""),size,face.bold.value_or(false),face.italic.value_or(false)};
            return lazyFontMetrics([measure,descriptor] {
              return measure&&descriptor.size>0?measure(descriptor):cssFontMetrics({},descriptor.size);
            });
          },.preferredDark=base.preferredDark,.systemColorsForScheme=[&base](SystemColor role,std::optional<ColorScheme> scheme) {
            return base.systemColorsForScheme?base.systemColorsForScheme(role,scheme):
              base.systemColors?base.systemColors(role):std::nullopt;
          }};
        // Ordinary inline properties exclude unsupported widget geometry and all.
        auto inlineMatches=matches;
        std::erase_if(inlineMatches,[](const auto& ranked) {
          return !ranked.node||(!supportsRichDeclaration(ranked.node->name)&&!css::customPropertyName(ranked.node->name));
        });
        typed=registeredTypography(inlineMatches,parentVariables,registrations,input,[](const auto&)->const BasicCssStyle* {return nullptr;});
        variables=std::move(typed->variables);
      }
      inheritedVariables.insert_or_assign(&node,variables);
      const bool rollback=hasComputedLayerRollback(matches,variables,environment);
      applyLayerCascade(next,authorBase,matches,rollback,[&](auto& state,const auto& ranked,const auto& lower) {
        const auto* declaration=ranked.node;
        if(!declaration||!supportsRichDeclaration(declaration->name)||declaration->name=="line-height"||
           declaration->name=="color"||declaration->name=="background-color")return;
        auto value=css::hasSubstitution(declaration->value)?css::substituteFunctions(declaration->value,variables,environment):std::optional(declaration->value);
        const bool layerReset=value&&layerRollbackKeyword(*value);
        if(layerReset)value="revert";
        applyComputedBasicDeclaration(state,parent,parent,*declaration,std::move(value),layerReset?&lower:&authorBase,
          {parent.fontSize,base.rootSize.value_or(base.size),next.fontSize,base.viewport,parentMetric,base.rootMetric,{},parentLine,base.rootLine,{}});
      });
      if(typed) {
        next.fontSize=typed->fontSize;next.family=typed->face.family;next.bold=typed->face.bold;
        next.italic=typed->face.italic;next.colorScheme=typed->scheme;
      }
      const auto elementMetric=typed?typed->metrics:lazyFontMetrics([&base,next] {
        text::FontDescriptor descriptor{next.family.value_or(""),next.fontSize.value_or(base.size),
          next.bold.value_or(false),next.italic.value_or(false)};
        return base.measure&&descriptor.size>0?base.measure(descriptor):cssFontMetrics({},descriptor.size);
      });
      auto lineMatches=matches;
      std::erase_if(lineMatches,[](const auto& ranked){return !ranked.node||ranked.node->name!="line-height";});
      next.lineHeight=typed?typed->lineHeight:cascadeLineHeight(lineMatches,variables,rollback,authorBase.lineHeight,parent.lineHeight,
        [](const auto&)->const BasicCssStyle* {return nullptr;},
        {parent.fontSize,base.rootSize.value_or(base.size),next.fontSize,base.viewport,parentMetric,
         base.rootMetric,elementMetric,parentLine,base.rootLine,{}});
      // Paint math can depend on the final inline font face/size/line
      // metrics. Resolve its independent cascade after typography.
      const auto elementLine=typed?typed->line:lazyLineMetric(next.lineHeight,next.fontSize,elementMetric);
      FontLengthReferences paintFonts{parent.fontSize,base.rootSize.value_or(base.size),next.fontSize,
        base.viewport,parentMetric,base.rootMetric,elementMetric,parentLine,base.rootLine,elementLine};
      computedSchemes.insert_or_assign(&node,next.colorScheme);
      paintFonts.darkScheme=next.colorScheme?next.colorScheme->usedDark(base.preferredDark).value_or(base.preferredDark):base.preferredDark;
      const auto paintBase=next;
      applyLayerCascade(next,paintBase,matches,rollback,[&](auto& state,const auto& ranked,const auto& lower) {
        const auto* declaration=ranked.node;
        if(!declaration||(declaration->name!="color"&&declaration->name!="background-color"))return;
        auto value=css::hasSubstitution(declaration->value)?css::substituteFunctions(declaration->value,variables,environment):std::optional(declaration->value);
        const bool layerReset=value&&layerRollbackKeyword(*value);
        if(layerReset)value="revert";
        const bool initialColor=declaration->name=="color"&&value&&css::detail::colorKeyword(*value)=="initial";
        applyComputedBasicDeclaration(state,parent,parent,*declaration,std::move(value),layerReset?&lower:&paintBase,paintFonts);
        if(initialColor&&base.initialForeground) {
          state.foreground=base.initialForeground;state.foregroundValue=computedSrgb(state.foreground);
          state.foregroundComputedSystem.reset();state.foregroundInherits=false;
        }
      });
      next.resolveSystemColors(base.systemColorsForScheme?SystemColorResolver([&](SystemColor role) {
        return base.systemColorsForScheme(role,next.colorScheme);
      }):base.systemColors);
      if(next.foregroundCurrentColor) {
        next.foreground=parent.foreground;next.foregroundValue=parent.foregroundValue;
        next.foregroundComputedSystem=parent.foregroundComputedSystem;
      }
      next.resolveForegroundExpression(parent.foregroundValue);
      const auto effective=next.foregroundValue?next.foregroundValue:
        next.foreground?computedSrgb(next.foreground):base.foregroundValue;
      next.resolveContextColors(effective);
      colors->insert_or_assign(&node,RichComputedColors{
        effective,next.backgroundValue,next.background,next.backgroundCurrentColor,next.backgroundExpression,next.forcedColorAdjust,
        next.foreground?next.foreground:parentColors.authorForegroundPaint,next.foregroundComputedSystem,next.backgroundComputedSystem,{}});
      if(next.backgroundCurrentColor)next.background=next.foreground?next.foreground:base.effectiveForeground;
      if(base.forcedPalette) {
        const auto adjust=next.forcedColorAdjust.value_or(ForcedColorAdjust::Auto);
        auto kind=base.hostInkKind;
        if(kind!=ForcedInkKind::Disabled) {
          if(node.tag==core::InlineTag::Mark)kind=ForcedInkKind::Mark;
          else if(semantic.link)kind=ForcedInkKind::Link;
        }
        // An Apple native foreground may not be representable as sRGB.
        // On opt-out preserve the unknown native fallback rather than
        // manufacturing black. Auto and explicit system roles are known.
        const auto author=next.foreground?next.foreground:parentColors.authorForegroundPaint;
        const bool preserve=adjust==ForcedColorAdjust::PreserveParentColor&&next.foregroundInherits&&parentColors.usedInk;
        if(auto ink=(adjust==ForcedColorAdjust::Auto||author||next.foregroundComputedSystem||preserve)
            ?forcedInk(*base.forcedPalette,adjust,author.value_or(Color{}),next.foregroundComputedSystem,
              kind,next.foregroundInherits,parentColors.usedInk):std::nullopt) {
          colors->at(&node).usedInk=ink;
          next.foreground=ink->color;
          if(next.background) {
            if(next.backgroundCurrentColor&&adjust!=ForcedColorAdjust::Auto)
              next.background=ink->color;
            else if(auto fill=forcedBackground(*base.forcedPalette,adjust,*next.background,
                      next.backgroundComputedSystem,*ink,kind))next.background=fill->color;
          }
        }
      }

      auto result = semantic;
      result.lineHeight = next.lineHeight;
      result.boldOverride = next.bold;
      result.italicOverride = next.italic;
      result.family = next.family;
      result.monospace = next.family == "monospace";
      // Preserve the established relative representation for positive
      // sizes under a positive paragraph; use absolute size only when
      // the relative representation cannot preserve a genuine zero.
      result.fontSize=(base.size==0||next.fontSize==0.f)?next.fontSize:std::nullopt;
      if (next.fontSize && std::isfinite(*next.fontSize) && base.size>0) result.scale = *next.fontSize / base.size;
      else result.scale = 1.f;
      result.foreground = next.foreground ? std::optional(inlineColor(*next.foreground)) : base.foreground;
      result.background = next.background ? std::optional(inlineColor(*next.background)) : inherited.background;
      result.highlight = false; // resolved explicitly, rather than hard-coded yellow/black
      // Decorations on an ancestor continue through descendant glyphs.
      result.underline = parent.underline.value_or(false) || next.underline.value_or(false);
      result.strike = parent.strike.value_or(false) || next.strike.value_or(false);
      return result;
    };
  }
}
