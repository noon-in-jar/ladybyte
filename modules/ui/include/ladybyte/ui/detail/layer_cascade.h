#pragma once
#include <ladybyte/css/layers.h>
#include <algorithm>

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

  inline std::vector<const css::Node*> orderedCssNodes(std::vector<RankedCssNode> declarations) {
    orderAuthorDeclarations(declarations);
    std::vector<const css::Node*> result;
    result.reserve(declarations.size());
    for(const auto& declaration:declarations)result.push_back(declaration.node);
    return result;
  }
}
