#pragma once
#include <ladybyte/css/layers.h>
#include <ladybyte/css/lexer.h>
#include <ladybyte/css/variables.h>
#include <ladybyte/ui/detail/css_values.h>
#include <map>
#include <algorithm>
#include <sstream>
#include <iomanip>
#include <locale>

namespace ladybyte::ui::detail {
  // A compact empty rank is the implicit final author layer. Retained
  // sheets without @layer do not allocate rank vectors on the hot path.
  inline const css::LayerRank& implicitLayerRank() {
    static const auto rank=css::LayerRegistry::unlayered();
    return rank;
  }
  inline css::LayerRank sheetLayer(const std::vector<css::LayeredRule>& ranks,std::size_t ordinal) {
    if(ranks.empty()||ranks.at(ordinal).layer==implicitLayerRank())return {};
    return ranks[ordinal].layer;
  }
  struct RankedCssNode {
    const css::Node* node{};
    css::LayerRank layer;
    bool inlineStyle{};
  };

  template<class T>
  bool needsAuthorOrdering(const std::vector<T>& declarations) {
    const auto normal=[](const auto& d){return !d.node||!d.node->important;};
    return std::ranges::any_of(declarations,[](const auto& d){return !d.layer.empty();})||
      !std::is_partitioned(declarations.begin(),declarations.end(),normal);
  }

  // Input is already ordered by ascending specificity and source order.
  // Sort stably by the strictly higher precedence components. Inline
  // element-attached declarations outrank stylesheet declarations with
  // equal importance independently of the stylesheet layer.
  template<class T>
  void orderAuthorDeclarations(std::vector<T>& declarations) {
    const auto normal=[](const auto& d){return !d.node||!d.node->important;};
    if(std::ranges::none_of(declarations,[](const auto& d){return !d.layer.empty();})) {
      if(!std::is_partitioned(declarations.begin(),declarations.end(),normal))
        std::stable_partition(declarations.begin(),declarations.end(),normal);
      return;
    }
    std::stable_sort(declarations.begin(),declarations.end(),[&](const auto& a,const auto& b){
      return css::compareAuthorLayerPriority(!normal(a),a.inlineStyle,a.layer.empty()?implicitLayerRank():a.layer,
        !normal(b),b.inlineStyle,b.layer.empty()?implicitLayerRank():b.layer)<0;
    });
  }

  inline bool layerRollbackKeyword(std::string_view value) {return css::layerRollbackKeyword(value);}

  // A rollback is not the previous winning declaration in priority order.
  // An important layer rollback also discards the interval between that
  // layer's normal and important positions. Thus the correct snapshot is
  // the normal prefix *before* the layer. Inline-important rollback is
  // special: remove element-attached values, retain stylesheet important.
  template<class T,class D,class Apply>
  void applyLayerCascade(T& current,const T& origin,const std::vector<D>& ordered,bool hasRollback,Apply apply) {
    if(!hasRollback) {
      for(const auto& d:ordered)apply(current,d,origin);
      return;
    }
    std::map<css::LayerRank,T> normalEnds;
    T sheet=origin;
    for(const auto& d:ordered) {
      const bool important=d.node&&d.node->important;
      const auto& layer=d.layer.empty()?implicitLayerRank():d.layer;
      const auto before=normalEnds.lower_bound(layer);
      const auto& prefix=before==normalEnds.begin()?origin:std::prev(before)->second;
      apply(current,d,d.inlineStyle?sheet:prefix);
      if(!d.inlineStyle) {
        if(!important) {
          sheet=current;
          normalEnds.insert_or_assign(layer,current);
        } else apply(sheet,d,prefix);
      }
    }
  }

  // Only standardized values supplied by the actual host are exposed.
  // Never query process environment variables or approximate future insets.
  inline css::EnvironmentValues cssEnvironment(const ViewportUnitReferences& viewport) {
    css::EnvironmentValues values;
    if(!viewport.safeArea)return values;
    auto add=[&](const char* name,float value) {
      if(!std::isfinite(value)||value<0)return;
      std::ostringstream stream;
      stream.imbue(std::locale::classic());
      stream<<std::setprecision(std::numeric_limits<float>::max_digits10)<<value<<"px";
      values.emplace(name,stream.str());
    };
    add("safe-area-inset-top",viewport.safeArea->top);
    add("safe-area-inset-right",viewport.safeArea->right);
    add("safe-area-inset-bottom",viewport.safeArea->bottom);
    add("safe-area-inset-left",viewport.safeArea->left);
    return values;
  }

  template<class D>
  css::CustomProperties computeLayerVariables(const std::vector<D>& ordered,const css::CustomProperties& inherited,const css::EnvironmentValues& environment={}) {
    const bool rollback=std::ranges::any_of(ordered,[](const auto& d){
      return d.node&&css::customPropertyName(d.node->name)&&layerRollbackKeyword(d.node->value);
    });
    css::CustomPropertyCascade cascade;
    if(!rollback) {
      for(const auto& d:ordered)if(d.node)cascade.add(*d.node);
    } else {
      using Winners=std::map<std::string,const css::Node*,std::less<>>;
      Winners winners;const Winners origin;
      applyLayerCascade(winners,origin,ordered,true,[](auto& current,const auto& d,const auto& lower) {
        if(!d.node)return;
        auto name=css::customPropertyName(d.node->name);
        if(!name)return;
        if(layerRollbackKeyword(d.node->value)) {
          auto found=lower.find(*name);
          if(found==lower.end())current.erase(*name);
          else current.insert_or_assign(*name,found->second);
        } else current.insert_or_assign(*name,d.node);
      });
      for(const auto& [name,node]:winners)cascade.add(*node);
    }
    return cascade.compute(inherited,environment);
  }

  template<class D>
  bool hasComputedLayerRollback(const std::vector<D>& ordered,const css::CustomProperties& properties,const css::EnvironmentValues& environment={}) {
    return std::ranges::any_of(ordered,[&](const auto& d) {
      if(!d.node||css::customPropertyName(d.node->name))return false;
      if(layerRollbackKeyword(d.node->value))return true;
      if(!css::hasSubstitution(d.node->value))return false;
      auto value=css::substituteFunctions(d.node->value,properties,environment);
      return value&&layerRollbackKeyword(*value);
    });
  }

  // Font size is a prerequisite for resolving em on ordinary properties.
  // Compute just this inherited longhand in author cascade order, including
  // layer rollback, all, var() and cached absolute declarations.
  template<class D,class CachedStyle>
  std::optional<float> cascadeFontSize(const std::vector<D>& ordered,
      const css::CustomProperties& properties,bool rollback,
      std::optional<float> origin,float parentFont,float rootForFont,
      CachedStyle cachedStyle,ViewportUnitReferences viewport={},FontMetricProvider parentMetrics={},FontMetricProvider rootMetrics={},LineMetricProvider parentLine={},LineMetricProvider rootLine={}) {
    const auto environment=cssEnvironment(viewport);
    auto size=origin;
    applyLayerCascade(size,origin,ordered,rollback,[&](auto& current,const auto& d,const auto& lower) {
      if(const auto* cached=cachedStyle(d)) {
        if(cached->fontSize)current=cached->fontSize;
        return;
      }
      if(!d.node||(d.node->name!="font-size"&&d.node->name!="all"))return;
      auto value=css::hasSubstitution(d.node->value)?css::substituteFunctions(d.node->value,properties,environment):
        std::optional(d.node->value);
      const bool layerReset=value&&layerRollbackKeyword(*value);
      if(layerReset)value="revert";
      auto node=*d.node;
      if(node.name=="all") {
        node.name="font-size";
        if(value&&!cssWideValue(*value))value.reset();
      }
      BasicCssStyle next, inherited, baseline;
      next.fontSize=current;
      inherited.fontSize=parentFont;
      baseline.fontSize=layerReset?lower:origin;
      applyComputedBasicDeclaration(next,inherited,inherited,node,std::move(value),&baseline,
        {parentFont,rootForFont,{},viewport,parentMetrics,rootMetrics,{},parentLine,rootLine,{}});
      current=next.fontSize;
    });
    return size;
  }

  template<class D,class CachedStyle>
  std::optional<text::LineHeight> cascadeLineHeight(const std::vector<D>& ordered,
      const css::CustomProperties& properties,bool rollback,
      std::optional<text::LineHeight> origin,std::optional<text::LineHeight> inheritedValue,
      CachedStyle cachedStyle,const FontLengthReferences& fonts) {
    auto line=origin;
    const auto environment=cssEnvironment(fonts.viewport);
    applyLayerCascade(line,origin,ordered,rollback,[&](auto& current,const auto& d,const auto& lower) {
      if(const auto* cached=cachedStyle(d)) {
        if(cached->lineHeight)current=cached->lineHeight;
        return;
      }
      if(!d.node||(d.node->name!="line-height"&&d.node->name!="all"))return;
      auto value=css::hasSubstitution(d.node->value)?css::substituteFunctions(d.node->value,properties,environment):
        std::optional(d.node->value);
      const bool reset=value&&layerRollbackKeyword(*value);
      if(reset)value="revert";
      auto node=*d.node;
      if(node.name=="all") {
        node.name="line-height";
        if(value&&!cssWideValue(*value))value.reset();
      }
      BasicCssStyle next,inherited,baseline;
      next.lineHeight=current;inherited.lineHeight=inheritedValue;
      baseline.lineHeight=reset?lower:origin;
      applyComputedBasicDeclaration(next,inherited,inherited,node,std::move(value),&baseline,fonts);
      current=next.lineHeight;
    });
    return line;
  }

  template<class D,class CachedStyle>
  std::optional<ColorScheme> cascadeColorScheme(const std::vector<D>& ordered,
      const css::CustomProperties& properties,bool rollback,const BasicCssStyle& origin,
      const BasicCssStyle& inherited,const BasicCssStyle& parent,CachedStyle cached,
      const css::EnvironmentValues& environment) {
    auto state=origin;
    applyLayerCascade(state,origin,ordered,rollback,[&](auto& current,const auto& d,const auto& lower) {
      if(const auto* simple=cached(d)) {
        if(simple->colorScheme)current.colorScheme=simple->colorScheme;
        return;
      }
      if(!d.node||(d.node->name!="color-scheme"&&d.node->name!="all"))return;
      auto value=css::hasSubstitution(d.node->value)?css::substituteFunctions(d.node->value,properties,environment):
        std::optional(d.node->value);
      const bool reset=value&&layerRollbackKeyword(*value);
      if(reset)value="revert";
      auto node=*d.node;
      if(node.name=="all") {
        if(value&&!cssWideValue(*value))value.reset();
        node.name="color-scheme";
      }
      applyComputedBasicDeclaration(current,inherited,parent,node,std::move(value),reset?&lower:&origin);
    });
    return state.colorScheme;
  }

  template<class D,class CachedStyle>
  BasicCssStyle cascadeFontAppearance(const std::vector<D>& ordered,
      const css::CustomProperties& properties,bool rollback,const BasicCssStyle& origin,
      const BasicCssStyle& inherited,const BasicCssStyle& parent,CachedStyle cached,
      const css::EnvironmentValues& environment) {
    auto face=origin;
    applyLayerCascade(face,origin,ordered,rollback,[&](auto& current,const auto& d,const auto& lower) {
      if(const auto* simple=cached(d)) {current.merge(*simple);return;}
      if(!d.node)return;
      const auto& name=d.node->name;
      if(name!="font-family"&&name!="font-weight"&&name!="font-style"&&name!="all")return;
      auto value=css::hasSubstitution(d.node->value)?css::substituteFunctions(d.node->value,properties,environment):
        std::optional(d.node->value);
      const bool reset=value&&layerRollbackKeyword(*value);
      if(reset)value="revert";
      auto node=*d.node;
      if(name=="all") {
        if(value&&!cssWideValue(*value))value.reset();
        for(auto property:{"font-family","font-weight","font-style"}) {
          node.name=property;
          applyComputedBasicDeclaration(current,inherited,parent,node,value,reset?&lower:&origin);
        }
      } else applyComputedBasicDeclaration(current,inherited,parent,node,value,reset?&lower:&origin);
    });
    return face;
  }

  inline std::vector<const css::Node*> orderedCssNodes(std::vector<RankedCssNode> declarations) {
    orderAuthorDeclarations(declarations);
    std::vector<const css::Node*> result;
    result.reserve(declarations.size());
    for(const auto& declaration:declarations)result.push_back(declaration.node);
    return result;
  }
}
