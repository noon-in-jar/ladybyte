#pragma once
#include <ladybyte/ui/panel.h>

namespace ladybyte::ui {
  /// Native semantic container. Ownership and the current stacking layout are
  /// inherited from Panel; tag identity is independent of visual appearance.
  template <Type K> requires (isSemanticContainer(K))
  class SemanticContainer final : public Panel {
    public:
      explicit SemanticContainer(Orientation axis = K == Type::Span
          ? Orientation::Horizontal : Orientation::Vertical, float spacing = 0)
        : Panel(axis, spacing) { type_ = K; }
  };

  using Div = SemanticContainer<Type::Div>;
  using Span = SemanticContainer<Type::Span>;
  using Address = SemanticContainer<Type::Address>;
  using Article = SemanticContainer<Type::Article>;
  using Aside = SemanticContainer<Type::Aside>;
  using Footer = SemanticContainer<Type::Footer>;
  using Header = SemanticContainer<Type::Header>;
  using Hgroup = SemanticContainer<Type::Hgroup>;
  using Main = SemanticContainer<Type::Main>;
  using Nav = SemanticContainer<Type::Nav>;
  using Section = SemanticContainer<Type::Section>;
  using Search = SemanticContainer<Type::Search>;
  using Figure = SemanticContainer<Type::Figure>;
  using Figcaption = SemanticContainer<Type::Figcaption>;
}  // namespace ladybyte::ui
