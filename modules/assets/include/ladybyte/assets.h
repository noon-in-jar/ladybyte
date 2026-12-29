#pragma once
#include <ladybyte/assets/application_resources.h>
#include <ladybyte/css.h>
#include <ladybyte/resources.h>

namespace ladybyte::ui {
  class Context;
}  // namespace ladybyte::ui

namespace ladybyte::assets {
  /// Memory-backed OpenType face, independent of any renderer.
  class Font {
      struct Face;
      std::shared_ptr<Face> face_;

    public:
      explicit Font(resources::ResourceHandle<resources::Bytes> data);
      std::string family, style;
      int weight{};
      bool italic{};
      /// Look up a Unicode scalar in the retained face. Zero indicates fallback is needed.
      uint32_t glyph(char32_t scalar) const;
  };

  /// Immutable resource data. Imports retain shared parses in source order.
  struct Stylesheet {
      struct Face {
          std::string family, uri;
          bool bold{}, italic{};
          css::Node source;
          std::size_t layerOrdinal{}; // flattened rule occurrence, not a local layer rank
      };

      std::string uri;
      css::Stylesheet styles;
      std::vector<resources::ResourceHandle<Stylesheet>> imports;
      std::vector<Face> fonts;
      std::vector<std::string> images;
  };

  /// Bind styles and URI-backed Image resources on the UI thread. The manager must outlive the context.
  void bindStyles(ui::Context& context, resources::ResourceManager& manager);
  /// Poll once per UI thread tick. Reload all contexts sharing this manager together.
  bool pollStyles(resources::ResourceManager& manager, std::span<ui::Context*> contexts);
  /// Register PNG, OpenType and CSS decoders once per manager.
  void registerLoaders(resources::ResourceManager& manager);
  /// Resolve imports, register native fonts and install styles on the UI thread.
  void applyStyleSheet(ui::Context& context, resources::ResourceManager& manager, std::string uri);
}  // namespace ladybyte::assets
