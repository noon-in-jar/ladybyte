#pragma once
#include <ladybyte/css/layers.h>
#include <ladybyte/css/media.h>
#include <ladybyte/css/supports.h>
#include <ladybyte/css/variables.h>
#include <ladybyte/ui/viewport.h>

#include <algorithm>
#include <limits>

namespace ladybyte::ui::detail {
  inline css::MediaEnvironment mediaEnvironment(SizeReference actual,ViewportUnitReferences references,
                                                bool distinctVariants) {
    auto number=[](std::optional<float> axis){
      return axis?double(*axis):std::numeric_limits<double>::quiet_NaN();
    };
    auto size=[&](SizeReference value)->std::optional<css::MediaSize>{
      if(!value.width||!value.height)return {};
      return css::MediaSize{*value.width,*value.height};
    };
    css::MediaEnvironment result{{number(actual.width),number(actual.height)}};
    if(distinctVariants)result.viewportVariants=css::MediaViewportVariants{
      size(references.small),size(references.large),size(references.dynamic)};
    return result;
  }
  inline css::MediaEnvironment mediaEnvironment(const ViewportMetrics& metrics,std::optional<bool> systemDark={},
                                                 std::optional<bool> reducedMotion={},
                                                 css::MediaInputCapabilities input={},
                                                 css::MediaAccessibilityPreferences accessibility={}) {
    auto result=mediaEnvironment({metrics.size.width,metrics.size.height},metrics.cssViewportReferences(),
      metrics.viewportVariants.has_value());
    if(std::isfinite(metrics.pixelRatio)&&metrics.pixelRatio>0)result.resolutionDppx=metrics.pixelRatio;
    result.preferredDark=systemDark;
    result.reducedMotion=reducedMotion;
    result.input=input;
    result.accessibility=accessibility;
    return result;
  }

  inline bool containsMedia(const css::Stylesheet& sheet) {
    auto visit=[](auto&& self,const css::Node& node)->bool {
      if(node.kind==css::NodeKind::AtRule) {
        auto word=css::identifierName(node.name);
        if(word){for(auto& c:*word)if(c>='A'&&c<='Z')c=char(c-'A'+'a');if(*word=="media")return true;}
      }
      return std::ranges::any_of(node.children,[&](const auto& child){return self(self,child);});
    };
    return std::ranges::any_of(sheet.rules,[&](const auto& rule){return visit(visit,rule);});
  }

  // A mapped selection may be empty (every media leaf inactive). Keep
  // that distinct from an unmapped unlayered, unconditional stylesheet.
  struct ActiveAuthorLayers {
    bool mapped{};
    std::vector<css::LayeredRule> ranks;
    std::optional<css::LayerRank> layer(std::size_t ordinal)const {
      if(!mapped)return css::LayerRank{};
      auto it=std::ranges::lower_bound(ranks,ordinal,{},&css::LayeredRule::sourceOrdinal);
      if(it==ranks.end()||it->sourceOrdinal!=ordinal)return {};
      if(it->layer==css::LayerRegistry::unlayered())return css::LayerRank{};
      return it->layer;
    }
  };
  inline ActiveAuthorLayers selectAuthorLayers(css::LayerRegistry& registry,const css::Stylesheet& sheet,
                                               bool hasLayers,bool hasMedia,const css::MediaEnvironment& media,const css::SupportsSelection& supports = {}) {
    if(!supports.empty())return {true,registry.append(sheet,media,supports)};
    if(!hasLayers&&!hasMedia)return {};
    return {true,hasMedia?registry.append(sheet,media):registry.append(sheet)};
  }
}
