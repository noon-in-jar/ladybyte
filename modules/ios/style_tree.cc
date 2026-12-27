#include "style_tree.h"
#include <ladybyte/css.h>
#include <ladybyte/ui/image_model.h>
#include <algorithm>
#include <sstream>

namespace ladybyte::ui::ios_detail {
  BackgroundPaint backgroundPaint(const BasicCssStyle& style, bool sceneRoot, bool visible) {
    if (sceneRoot) return {visible ? style.background : std::nullopt, {}, style.background.has_value()};
    return {{}, style.background, style.background.has_value()};
  }

  UniformBorder uniformBorder(const BasicCssStyle& style) {
    UniformBorder result;
    struct Edge { float width{}; BorderStyle kind = BorderStyle::Solid; std::optional<Color> color; bool operator==(const Edge&) const = default; };
    auto resolve = [&](const detail::Line& line) {
      auto kind = line.style.value_or(BorderStyle::Solid);
      const auto width = kind == BorderStyle::None || kind == BorderStyle::Hidden ? 0.f
        : line.width.value_or(line.style ? 3.f : 0.f);
      return width == 0 ? Edge{} : Edge{width, kind, line.currentColor ? style.foreground : line.color};
    };
    const auto first = resolve(style.frame.sides.front());
    result.mixedSides = (first.width && first.kind != BorderStyle::Solid)
      || std::ranges::any_of(style.frame.sides, [&](const auto& line) { return resolve(line) != first; });
    if (!result.mixedSides) { result.width = first.width; result.color = first.color; }
    result.radius = style.frame.corners.front().value_or(0);
    result.mixedCorners = std::ranges::any_of(style.frame.corners, [&](const auto& radius) {
      return radius.value_or(0) != result.radius;
    });
    if (result.mixedCorners) result.radius = 0;
    const auto& outline = style.frame.outline;
    result.outline = outline.width || outline.style || outline.color || outline.currentColor || style.frame.offset;
    return result;
  }

  namespace {
    std::string reference(const std::string& base, std::string path) {
      if (!path.contains("://")) {
        if (path.empty() || path.starts_with('/') || path.contains(':'))
          throw std::invalid_argument("Invalid stylesheet import");
        path = base.substr(0, base.rfind('/') + 1) + path;
      }
      detail::validateImageUri(path); // Shared canonical public bundle URI grammar.
      return path;
    }
  }

  StyleTree::StyleTree(Loader loader, Warning warning, const std::vector<std::string>& manifest)
    : loader_(std::move(loader)), warning_(std::move(warning)) {
    for (const auto& uri : manifest) append(manifest_, uri);
    reset();
  }
  void StyleTree::reset() { nodes_.clear(); globals_ = manifest_; direction_ = Direction::LeftToRight; }
  bool StyleTree::direction(int handle, std::optional<Direction> value) {
    if (!handle) {
      auto next = value.value_or(Direction::LeftToRight);
      if (direction_ == next) return false;
      direction_ = next;
    } else {
      auto& current = nodes_.at(handle).direction;
      if (current == value) return false;
      current = value;
    }
    return true;
  }
  void StyleTree::add(int handle, Type type) { nodes_.emplace(handle, Node{type}); }
  void StyleTree::remove(int handle) {
    nodes_.erase(handle);
    for (auto& [id, node] : nodes_) if (node.parent == handle) node.parent = 0;
  }
  bool StyleTree::place(int handle, int parent) {
    auto& node = nodes_.at(handle);
    if (node.parent == parent) return false;
    for (int ancestor = parent; ancestor; ancestor = nodes_.at(ancestor).parent)
      if (ancestor == handle) throw std::logic_error("Style tree cycle");
    node.parent = parent;
    return true;
  }
  bool StyleTree::identity(int handle, const std::string& id) {
    auto& value = nodes_.at(handle).id;
    if (value == id) return false;
    value = id;
    return true;
  }
  bool StyleTree::classes(int handle, const std::string& values) {
    std::istringstream input(values);
    std::vector<std::string> classes;
    for (std::string part; input >> part;) classes.push_back(std::move(part));
    auto& value = nodes_.at(handle).classes;
    if (value == classes) return false;
    value = std::move(classes);
    return true;
  }
  void StyleTree::warn(std::string message) {
    if (warnings_.insert(message).second && warning_) warning_(message);
  }
  StyleTree::Declarations StyleTree::declarations(const css::Node& rule) {
    Declarations result;
    for (const auto& declaration : rule.children) {
      if (declaration.kind == css::NodeKind::Declaration && css::customPropertyName(declaration.name)) {
        if (!css::validVarSyntax(declaration.value)) throw std::invalid_argument("Invalid custom property var()");
        result.raw.push_back(declaration);
        result.dynamic = true;
      } else if (declaration.kind != css::NodeKind::Declaration || declaration.important
          || declaration.name == "border-image" || declaration.name.starts_with("border-image-")) {
        warn("Apple UI CSS skips " + declaration.name);
      } else if (css::hasVar(declaration.value)) {
        if (detail::supportsBasicDeclaration(declaration.name)) {
          if (!css::validVarSyntax(declaration.value)) throw std::invalid_argument("Invalid var() syntax");
          result.raw.push_back(declaration);
          result.dynamic = true;
        }
        else warn("Apple UI CSS skips " + declaration.name);
      } else if (detail::cssWideValue(declaration.value) && detail::supportsBasicDeclaration(declaration.name)) {
        result.raw.push_back(declaration); result.dynamic=true;
      } else {
        if (detail::applyBasicDeclaration(result.simple, declaration)) {
          result.raw.push_back(declaration);
          if (declaration.name == "direction" || detail::logicalDeclaration(declaration.name)) result.dynamic = true;
        }
        else warn("Apple UI CSS skips " + declaration.name);
      }
    }
    return result;
  }
  StyleTree::Declarations StyleTree::parseInline(std::string_view source) {
    auto parsed = css::parse("*{" + std::string(source) + "}");
    if (!parsed) throw std::invalid_argument(parsed.error().message);
    if (parsed->rules.size() != 1 || parsed->rules[0].kind != css::NodeKind::StyleRule
        || parsed->rules[0].name != "*") throw std::invalid_argument("Expected inline declarations");
    return declarations(parsed->rules[0]);
  }
  void StyleTree::validateInline(std::string_view source) { (void)parseInline(source); }
  bool StyleTree::inlineStyle(int handle, std::string_view source) {
    auto& node = nodes_.at(handle);
    if (node.declarations == source) return false;
    auto parsed = parseInline(source);
    node.declarations = source;
    node.local = std::move(parsed);
    return true;
  }
  std::shared_ptr<const StyleTree::Sheet> StyleTree::acquire(const std::string& uri) {
    if (uri.empty()) throw std::invalid_argument("Empty stylesheet URI");
    detail::validateImageUri(uri);
    if (auto existing = cache_.find(uri); existing != cache_.end()) return existing->second;
    if (!loader_ || loading_.size() >= 128 || !loading_.insert(uri).second)
      throw std::invalid_argument("Missing loader, circular or deeply nested stylesheet: " + uri);
    try {
      auto text = loader_(uri);
      if (text.size() > 16 * 1024 * 1024) throw std::invalid_argument("Stylesheet too large");
      auto parsed = css::parse(text);
      if (!parsed) throw std::invalid_argument(uri + ": " + parsed.error().message);
      auto sheet = std::make_shared<Sheet>();
      for (const auto& node : parsed->rules) {
        if (node.kind == css::NodeKind::AtRule && node.name == "import") {
          auto path = css::parseUrl(node, node.value);
          if (!path) throw std::invalid_argument(path.error().message);
          auto imported = acquire(reference(uri, *path));
          if (sheet->size() + imported->size() > 100000) throw std::invalid_argument("Stylesheet import limit");
          sheet->insert(sheet->end(), imported->begin(), imported->end());
        } else if (node.kind == css::NodeKind::StyleRule) {
          std::optional<detail::CssSelector> selector;
          try { selector = detail::parseSelector(node.name); }
          catch (const std::invalid_argument&) { warn("Apple UI CSS skips selector " + node.name); }
          if (!selector) continue;
          if (!selector->pseudo.empty() && selector->pseudo != ":root") {
            warn("Apple UI CSS skips selector " + node.name);
            continue;
          }
          if (sheet->size() >= 100000) throw std::invalid_argument("Stylesheet rule limit");
          sheet->push_back({std::move(*selector), declarations(node)});
        } else warn("Apple UI CSS skips @" + node.name);
      }
      loading_.erase(uri);
      cache_.emplace(uri, sheet);
      return sheet;
    } catch (...) { loading_.erase(uri); throw; }
  }
  bool StyleTree::append(Sheets& sheets, const std::string& uri) {
    if (std::ranges::any_of(sheets, [&](const auto& sheet) { return sheet.first == uri; })) return false;
    auto sheet = acquire(uri);
    sheets.emplace_back(uri, std::move(sheet));
    return true;
  }
  bool StyleTree::global(const std::string& uri) { return append(globals_, uri); }
  bool StyleTree::boundary(int handle, bool value) {
    auto& node = nodes_.at(handle);
    const bool changed = node.boundary != value || !node.scopes.empty();
    node.boundary = value;
    node.scopes.clear();
    return changed;
  }
  bool StyleTree::scoped(int handle, const std::string& uri) { return append(nodes_.at(handle).scopes, uri); }

  BasicCssStyle StyleTree::resolve(int handle) const {
    std::vector<const Node*> ancestors;
    for (int id = handle; id;) {
      const auto& node = nodes_.at(id);
      ancestors.push_back(&node);
      id = node.parent;
    }
    BasicCssStyle result;
    css::CustomProperties properties;
    const Node* scope = nullptr;
    for (auto it = ancestors.rbegin(); it != ancestors.rend(); ++it) {
      const auto* node = *it;
      if (node->boundary) scope = node;
      std::vector<const Rule*> matches;
      auto collect = [&](const Sheets& sheets) {
        for (auto& [uri, sheet] : sheets)
          for (auto& rule : *sheet)
            if (rule.selector.matches(node->type, node->id, node->classes, !node->parent))
              matches.push_back(&rule);
      };
      collect(globals_);
      if (scope) collect(scope->scopes);
      std::ranges::stable_sort(matches, {}, [](const Rule* rule) { return rule->selector.rank; });
      std::vector<const Declarations*> declarations;
      for (const auto* rule : matches) declarations.push_back(&rule->declarations);
      declarations.push_back(&node->local);
      css::CustomPropertyCascade cascade;
      for (auto group : declarations) if (group->dynamic)
        for (const auto& d : group->raw) cascade.add(d);
      properties = cascade.compute(properties);
      BasicCssStyle parent = std::move(result), inherited;
      inherited.inheritText(parent);
      result = inherited;
      if (node->direction) result.direction = node->direction;
      auto computedDirection = result;
      for (auto group : declarations) for (const auto& d : group->raw)
        if (d.name=="direction") detail::applyComputedBasicDeclaration(computedDirection,inherited,parent,d,
          css::hasVar(d.value)?css::substituteVars(d.value,properties):std::optional(d.value));
      auto resolvedDirection=computedDirection.direction.value_or(direction_);
      for (auto group : declarations) {
        if (!group->dynamic) { result.merge(group->simple); continue; }
        for (const auto& d : group->raw) {
          if (css::customPropertyName(d.name)) continue;
          if (detail::logicalDeclaration(d.name)) detail::applyLogicalDeclaration(result,inherited,parent,d,
              css::hasVar(d.value)?css::substituteVars(d.value,properties):std::optional(d.value),resolvedDirection);
          else if (css::hasVar(d.value) || d.name == "direction" || detail::cssWideValue(d.value))
            detail::applyComputedBasicDeclaration(result,inherited,parent,d,
              css::hasVar(d.value) ? css::substituteVars(d.value,properties) : std::optional<std::string>(d.value));
          else detail::applyBasicDeclaration(result,d);
        }
      }

    }
    result.textDirection = result.direction;
    result.direction = result.direction.value_or(direction_);
    return result;
  }
}
