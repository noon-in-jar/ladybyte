#pragma once
#include <ladybyte/css/ast.h>
#include <ladybyte/css/export.h>

#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace ladybyte::css {
  // A sibling index at each layer nesting level, terminated by the
  // implicit final sublayer. Lexicographic order is normal cascade order.
  using LayerRank=std::vector<std::uint32_t>;

  struct LayeredRule {
    const Node* rule{};
    LayerRank layer;
  };

  // Registry is per cascade origin and encapsulation context. Append
  // sheets in document order. The returned pointers borrow the source
  // stylesheet; unknown/conditional at-rules remain with their assigned
  // rank for the caller to handle, rather than being silently flattened.
  class LB_CSS_API LayerRegistry {
    public:
      std::vector<LayeredRule> append(const Stylesheet&);
      static LayerRank unlayered();
      bool hasLayers() const { return !roots_.empty(); }
    private:
      struct Layer {
        std::optional<std::string> name;
        std::vector<Layer> children;
      };
      std::vector<Layer> roots_;
  };

  // The ordering key is intentionally independent of widget selectors.
  // Source order breaks ties after exact specificity. Inline declarations
  // are separately ordered above stylesheet declarations of equal importance.
  struct AuthorPriority {
    bool important{}, inlineStyle{};
    LayerRank layer=LayerRegistry::unlayered();
    std::array<unsigned,3> specificity{};
    std::size_t sourceOrder{};
  };

  LB_CSS_API bool layerRollbackKeyword(std::string_view);
  LB_CSS_API std::strong_ordering compareAuthorLayerPriority(bool aImportant,bool aInline,const LayerRank& a,
    bool bImportant,bool bInline,const LayerRank& b);
  LB_CSS_API std::strong_ordering compareAuthorPriority(const AuthorPriority&,const AuthorPriority&);
}
