#pragma once
#include <ladybyte/css/source_location.h>

#include <vector>

namespace ladybyte::css {
  enum class NodeKind {
    StyleRule,
    AtRule,
    Declaration
  };

  /// Ordered syntax node. Style rules store the selector in name.
  /// At-rules store the keyword without @ and the prelude in value.
  /// Declarations store the property and its value without !important.
  struct Node {
      NodeKind kind;
      SourceRange range;
      std::string name, value;
      bool important{}, hasBlock{};
      std::vector<Node> children;
      /// Virtual origin retained when composing imported declarations.
      std::string sourceUri;
  };

  struct Stylesheet {
      SourceRange range;
      std::vector<Node> rules;
  };
}  // namespace ladybyte::css
