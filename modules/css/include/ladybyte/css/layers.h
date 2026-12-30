#pragma once
#include <ladybyte/css/ast.h>
#include <ladybyte/css/export.h>

#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <limits>

namespace ladybyte::css {
  struct MediaEnvironment;
  class SupportsSelection;
  // A sibling index at each layer nesting level, terminated by the
  // implicit final sublayer. Lexicographic order is normal cascade order.
  using LayerRank=std::vector<std::uint32_t>;

  struct LayeredRule {
    const Node* rule{};
    LayerRank layer;
    std::vector<const Node*> scopes; // outermost to innermost @scope rules
    std::size_t sourceOrdinal{}; // stable leaf index within this sheet
  };

  // Registry is per cascade origin and encapsulation context. Append
  // sheets in document order. The returned pointers borrow the source
  // stylesheet; unknown/conditional at-rules remain with their assigned
  // rank for the caller to handle, rather than being silently flattened.
  class LB_CSS_API LayerRegistry {
    public:
      std::vector<LayeredRule> append(const Stylesheet&);
      // Compile every potential @media leaf, or select only currently active
      // leaves and layers. Source ordinals match across the two traversals,
      // including branches skipped during selection.
      std::vector<LayeredRule> appendAllMedia(const Stylesheet&);
      std::vector<LayeredRule> append(const Stylesheet&,const MediaEnvironment&);
      // Both traversals permanently exclude unsupported feature groups;
      // the media-aware overload also selects current viewport conditions.
      std::vector<LayeredRule> appendAllMedia(const Stylesheet&,const SupportsSelection&);
      std::vector<LayeredRule> append(const Stylesheet&,const MediaEnvironment&,const SupportsSelection&);
      static LayerRank unlayered();
      bool hasLayers() const { return !roots_.empty(); }
    private:
      struct Layer {
        std::optional<std::string> name;
        std::vector<Layer> children;
      };
      std::vector<Layer> roots_;
      std::vector<LayeredRule> appendImpl(const Stylesheet&,bool traverseMedia,const MediaEnvironment*,const SupportsSelection*);
  };

  // The ordering key is intentionally independent of widget selectors.
  // Scope proximity follows exact specificity; source order breaks ties. Inline declarations
  // are separately ordered above stylesheet declarations of equal importance.
  struct AuthorPriority {
    bool important{}, inlineStyle{};
    LayerRank layer=LayerRegistry::unlayered();
    std::array<unsigned,3> specificity{};
    std::size_t sourceOrder{};
    // Unscoped style rules have infinite proximity. Smaller distances
    // are stronger and outrank source order, not specificity or layers.
    std::size_t scopeDistance=std::numeric_limits<std::size_t>::max();
  };

  LB_CSS_API bool layerRollbackKeyword(std::string_view);
  LB_CSS_API std::strong_ordering compareAuthorLayerPriority(bool aImportant,bool aInline,const LayerRank& a,
    bool bImportant,bool bInline,const LayerRank& b);
  LB_CSS_API std::strong_ordering compareAuthorPriority(const AuthorPriority&,const AuthorPriority&);
}
