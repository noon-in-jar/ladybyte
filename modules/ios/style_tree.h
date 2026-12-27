#pragma once
#include <ladybyte/ui/detail/css_values.h>
#include <ladybyte/ui/theme_tokens.h>

#include <functional>
#include <map>
#include <memory>
#include <set>
#include <utility>

namespace ladybyte::ui::ios_detail {
  using detail::BasicCssStyle;

  struct UniformBorder {
      float width{}, radius{};
      std::optional<Color> color;
      bool mixedSides{}, mixedCorners{}, outline{};
      bool operator==(const UniformBorder&) const = default;
  };
  UniformBorder uniformBorder(const BasicCssStyle&);

  // An authored root color belongs to the scene, not both the root surface
  // and scene (which would blend translucent colors twice).
  struct BackgroundPaint {
      std::optional<Color> scene, surface;
      bool suppressNative{};
  };
  BackgroundPaint backgroundPaint(const BasicCssStyle&, bool sceneRoot, bool visible);

  /// Renderer-independent projection of the native basic style cascade.
  /// The scene provides only bundled stylesheet bytes; no URL fetching.
  class StyleTree {
    public:
      using Loader = std::function<std::string(const std::string&)>;
      using Warning = std::function<void(const std::string&)>;
      StyleTree(Loader, Warning, const std::vector<std::string>& manifest);
      void reset();
      void setThemeTokens(std::optional<ThemeTokens> tokens) { themeTokens_ = std::move(tokens); }
      void add(int handle, Type);
      void remove(int handle);
      bool place(int handle, int parent);
      bool identity(int handle, const std::string&);
      bool classes(int handle, const std::string&);
      void validateInline(std::string_view);
      bool inlineStyle(int handle, std::string_view);
      bool boundary(int handle, bool);
      bool scoped(int handle, const std::string&);
      bool global(const std::string&);
      BasicCssStyle resolve(int handle, State state = {}) const;
      void warn(std::string);
    private:
      struct Rule {
          detail::CssSelector selector;
          BasicCssStyle style;
      };
      using Sheet = std::vector<Rule>;
      using Sheets = std::vector<std::pair<std::string, std::shared_ptr<const Sheet>>>;
      struct Node {
          Type type;
          int parent{};
          std::string id, declarations;
          std::vector<std::string> classes;
          BasicCssStyle local;
          bool boundary{};
          Sheets scopes;
      };
      BasicCssStyle declarations(const css::Node&);
      BasicCssStyle parseInline(std::string_view);
      std::shared_ptr<const Sheet> acquire(const std::string&);
      bool append(Sheets&, const std::string&);
      Loader loader_;
      Warning warning_;
      std::set<std::string> warnings_, loading_;
      std::map<std::string, std::shared_ptr<const Sheet>> cache_;
      Sheets manifest_, globals_;
      std::map<int, Node> nodes_;
      std::optional<ThemeTokens> themeTokens_;
  };
}
