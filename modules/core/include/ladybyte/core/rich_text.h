#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ladybyte::core {
  /// Owned inline text tree. These nodes are not independently mounted widgets.
  enum class InlineTag { Text, Strong, Em, B, I, Code, Kbd, Samp, Small, Sub, Sup,
    Span, Br, Abbr, Bdi, Bdo, Cite, Data, Dfn, Mark, Q, S, Time, U, Var, Ins, Del, Wbr, Ruby, Rt, Rp };
  inline constexpr std::array<std::string_view, 31> inlineNames{
    "", "strong", "em", "b", "i", "code", "kbd", "samp", "small", "sub", "sup",
    "span", "br", "abbr", "bdi", "bdo", "cite", "data", "dfn", "mark", "q",
    "s", "time", "u", "var", "ins", "del", "wbr", "ruby", "rt", "rp"};
  constexpr std::string_view inlineTagName(InlineTag tag) {
    auto i = static_cast<std::size_t>(tag);
    if (i > static_cast<std::size_t>(InlineTag::Rp)) throw std::invalid_argument("Unknown inline tag");
    return inlineNames[i];
  }
  inline InlineTag parseInlineTag(std::string_view name) {
    for (std::size_t i = 1; i <= static_cast<std::size_t>(InlineTag::Rp); ++i)
      if (inlineNames[i] == name) return static_cast<InlineTag>(i);
    throw std::invalid_argument("Unknown inline tag");
  }

  /// Reject overlong encodings, surrogates, NUL, and out-of-range scalars on every backend.
  inline void validateInlineUtf8(std::string_view value) {
    for (std::size_t i = 0; i < value.size();) {
      auto a = static_cast<unsigned char>(value[i++]);
      if (a == 0) throw std::invalid_argument("NUL in inline text");
      if (a < 0x80) continue;
      unsigned count = a >= 0xc2 && a <= 0xdf ? 1 : a >= 0xe0 && a <= 0xef ? 2 : a >= 0xf0 && a <= 0xf4 ? 3 : 0;
      if (!count || i + count > value.size()) throw std::invalid_argument("Invalid inline UTF-8");
      std::uint32_t cp = a & (0x7f >> (count + 1));
      for (unsigned j = 0; j < count; ++j) {
        auto b = static_cast<unsigned char>(value[i++]);
        if ((b & 0xc0) != 0x80) throw std::invalid_argument("Invalid inline UTF-8");
        cp = (cp << 6) | (b & 0x3f);
      }
      if (cp < (count == 1 ? 0x80u : count == 2 ? 0x800u : 0x10000u)
          || (cp >= 0xd800 && cp <= 0xdfff) || cp > 0x10ffff)
        throw std::invalid_argument("Invalid inline UTF-8");
    }
  }

  struct InlineStyle {
    bool bold{}, italic{}, monospace{}, underline{}, strike{}, highlight{};
    float scale = 1, rise{};
    bool operator==(const InlineStyle&) const = default;
  };

  using InlineAttributes = std::vector<std::pair<std::string, std::string>>;
  inline bool inlineAttributeAllowed(InlineTag tag, std::string_view name) {
    return (tag == InlineTag::Abbr && name == "title") ||
      (tag == InlineTag::Data && name == "value") ||
      ((tag == InlineTag::Time || tag == InlineTag::Ins || tag == InlineTag::Del) && name == "datetime") ||
      ((tag == InlineTag::Q || tag == InlineTag::Ins || tag == InlineTag::Del) && name == "cite") ||
      ((tag == InlineTag::Bdi || tag == InlineTag::Bdo) && name == "dir");
  }

  class RichText {
    friend class RichTextReceiver;
    public:
      struct Node {
        InlineTag tag;
        std::string text;
        std::vector<Node> children;
        InlineAttributes attributes;
        bool operator==(const Node&) const = default;
        std::string_view attribute(std::string_view name) const {
          for (const auto& [key, value] : attributes) if (name == key) return value;
          return {};
        }
      };
      struct RubyRun;
      // A ruby run occupies one inline layout object. Its text is the logical
      // base, never the pronunciation or fallback delimiters; the two shaped
      // rows retain their own nested formatting.
      struct Run {
        std::string text;
        InlineStyle style;
        std::shared_ptr<const RubyRun> ruby;
      };
      struct RubyRun { std::vector<Run> base, annotation; };
      RichText() : depth_(0) {}
      static RichText text(std::string_view value) {
        validateInlineUtf8(value);
        RichText result;
        if (!value.empty()) result.nodes_.push_back({InlineTag::Text, std::string(value), {}, {}});
        return result;
      }
      static RichText mark(InlineTag tag, RichText children = {}, InlineAttributes attrs = {}) {
        if (tag == InlineTag::Text || ((tag == InlineTag::Br || tag == InlineTag::Wbr) && !children.nodes_.empty()))
          throw std::invalid_argument("Invalid inline tag children");
        (void)inlineTagName(tag);
        std::ranges::sort(attrs, {}, &InlineAttributes::value_type::first);
        for (std::size_t i = 0; i < attrs.size(); ++i) {
          const auto& [key, value] = attrs[i];
          if (!inlineAttributeAllowed(tag, key) || (i && attrs[i-1].first == key))
            throw std::invalid_argument("Invalid inline attribute");
          validateInlineUtf8(value);
          if (key == "dir" && value != "ltr" && value != "rtl" &&
              !(tag == InlineTag::Bdi && value == "auto"))
            throw std::invalid_argument("Invalid inline direction");
        }
        if (tag == InlineTag::Bdo && std::ranges::none_of(attrs, [](auto& attr) { return attr.first == "dir"; }))
          throw std::invalid_argument("Bdo requires dir=ltr or dir=rtl");
        if (tag == InlineTag::Ruby) (void)rubyGroups(children.nodes_);
        RichText result;
        if (children.depth_ >= 256) throw std::invalid_argument("Inline text nesting limit");
        result.depth_ = children.depth_ + 1;
        result.nodes_.push_back({tag, {}, std::move(children.nodes_), std::move(attrs)});
        return result;
      }
      template<class... Children>
      static RichText join(Children&&... children) {
        RichText result;
        (result.append(std::forward<Children>(children)), ...);
        return result;
      }
      const auto& nodes() const { return nodes_; }
      bool operator==(const RichText&) const = default;
      std::vector<Run> runs(bool formattingControls = true) const {
        std::vector<Run> result;
        flatten(nodes_, {}, result, formattingControls, 0);
        return result;
      }
      std::string plain() const {
        std::string result;
        for (auto& run : runs(false)) result += run.text;
        return result;
      }
    private:
      void append(RichText text) {
        depth_ = std::max(depth_, text.depth_);
        for (auto& node : text.nodes_) nodes_.push_back(std::move(node));
      }
      void append(std::string_view text) { append(RichText::text(text)); }
      struct RubyGroup {
        std::vector<const Node*> base;
        const Node* annotation = nullptr;
      };
      static bool whitespace(std::string_view text) {
        return std::ranges::all_of(text, [](char c) {
          return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f';
        });
      }
      static const Node& actualNode(const Node& node) { return node; }
      static const Node& actualNode(const Node* node) { return *node; }
      static bool rubyRowNode(const Node& node) {
        if (node.tag == InlineTag::Ruby || node.tag == InlineTag::Rt || node.tag == InlineTag::Rp ||
            node.tag == InlineTag::Br || node.tag == InlineTag::Wbr ||
            (node.tag == InlineTag::Text && node.text.find_first_of("\r\n") != std::string::npos))
          return false;
        return std::ranges::all_of(node.children, rubyRowNode);
      }
      template<class Nodes>
      static bool hasVisibleBase(const Nodes& nodes) {
        return std::ranges::any_of(nodes, [](const auto& item) {
          const auto& node = actualNode(item);
          return (node.tag == InlineTag::Text && !whitespace(node.text)) ||
                 hasVisibleBase(node.children);
        });
      }
      // HTML's base/rt sequence, with optional rp fallback delimiters. A
      // group is atomic in native layout (no line break through pronunciation).
      // Trailing unannotated base content remains ordinary inline text.
      static std::vector<RubyGroup> rubyGroups(const std::vector<Node>& children) {
        std::vector<RubyGroup> groups;
        RubyGroup pending;
        bool openingRp = false, closingRp = false, sawRt = false, justAnnotated = false;
        for (const auto& node : children) {
          if (node.tag == InlineTag::Rt) {
            if (!hasVisibleBase(pending.base) || !std::ranges::all_of(node.children, rubyRowNode))
              throw std::invalid_argument("Rt requires a preceding ruby base and single-line phrasing content");
            pending.annotation = &node;
            groups.push_back(std::move(pending));
            pending = {};
            sawRt = justAnnotated = true;
            openingRp = false;
            closingRp = false;
          } else if (node.tag == InlineTag::Rp) {
            if (!std::ranges::all_of(node.children, rubyRowNode))
              throw std::invalid_argument("Invalid ruby fallback content");
            if (hasVisibleBase(pending.base) && !openingRp) openingRp = true;
            else if (justAnnotated && !closingRp) closingRp = true;
            else throw std::invalid_argument("Rp must delimit an Rt annotation");
          } else {
            if (node.tag == InlineTag::Text && whitespace(node.text) &&
                (openingRp || (justAnnotated && pending.base.empty()))) continue;
            if (openingRp || !rubyRowNode(node))
              throw std::invalid_argument("Ruby requires single-line phrasing content and Rt annotations");
            pending.base.push_back(&node);
            justAnnotated = false;
          }
        }
        if (openingRp || !sawRt) throw std::invalid_argument("Ruby requires an Rt annotation");
        if (!pending.base.empty()) groups.push_back(std::move(pending));
        return groups;
      }
      static void add(std::vector<Run>& out, std::string_view text, InlineStyle style) {
        if (text.empty()) return;
        if (!out.empty() && !out.back().ruby && out.back().style == style) out.back().text += text;
        else out.push_back({std::string(text), style});
      }
      template<class Nodes>
      static void flatten(const Nodes& nodes, InlineStyle style,
        std::vector<Run>& out, bool controls, unsigned quoteDepth) {
        for (const auto& item : nodes) {
          const auto& node = actualNode(item);
          if (node.tag == InlineTag::Text) { add(out, node.text, style); continue; }
          if (node.tag == InlineTag::Br) { add(out, "\n", style); continue; }
          if (node.tag == InlineTag::Wbr) { if (controls) add(out, "\xe2\x80\x8b", style); continue; }
          if (node.tag == InlineTag::Rt || node.tag == InlineTag::Rp)
            throw std::invalid_argument("Rt and Rp are direct children of Ruby");
          if (node.tag == InlineTag::Ruby) {
            for (const auto& group : rubyGroups(node.children)) {
              if (!controls || !group.annotation || group.annotation->children.empty()) {
                flatten(group.base, style, out, controls, quoteDepth);
                continue;
              }
              auto ruby = std::make_shared<RubyRun>();
              flatten(group.base, style, ruby->base, controls, quoteDepth);
              auto small = style;
              // Inherit phrasing emphasis but no outer baseline shift on the
              // annotation; its independent row is positioned above the base.
              small.scale *= .5f;
              small.rise = 0;
              flatten(group.annotation->children, small, ruby->annotation, controls, quoteDepth);
              std::string base;
              for (const auto& run : ruby->base) base += run.text;
              if (!base.empty()) out.push_back({std::move(base), style, std::move(ruby)});
            }
            continue;
          }
          auto next = style;
          switch (node.tag) {
            case InlineTag::Strong: case InlineTag::B: next.bold = true; break;
            case InlineTag::Em: case InlineTag::I: case InlineTag::Cite: case InlineTag::Dfn: case InlineTag::Var: next.italic = true; break;
            case InlineTag::Code: case InlineTag::Kbd: case InlineTag::Samp: next.monospace = true; break;
            case InlineTag::Sub: next.rise -= .2f * next.scale; next.scale *= .75f; break;
            case InlineTag::Sup: next.rise += .35f * next.scale; next.scale *= .75f; break;
            case InlineTag::Small: next.scale *= .83f; break;
            case InlineTag::U: case InlineTag::Ins: next.underline = true; break;
            case InlineTag::S: case InlineTag::Del: next.strike = true; break;
            case InlineTag::Mark: next.highlight = true; break;
            default: break;
          }
          next.scale = std::max(.1f, next.scale);
          if (node.tag == InlineTag::Bdi && controls) {
            auto dir = node.attribute("dir");
            add(out, dir == "ltr" ? "\xe2\x81\xa6" : dir == "rtl" ? "\xe2\x81\xa7" : "\xe2\x81\xa8", next);
          }
          if (node.tag == InlineTag::Bdo && controls)
            add(out, node.attribute("dir") == "rtl" ? "\xe2\x80\xae" : "\xe2\x80\xad", next);
          if (node.tag == InlineTag::Q) add(out, quoteDepth % 2 ? "\xe2\x80\x98" : "\xe2\x80\x9c", next);
          flatten(node.children, next, out, controls, quoteDepth + (node.tag == InlineTag::Q));
          if (node.tag == InlineTag::Q) add(out, quoteDepth % 2 ? "\xe2\x80\x99" : "\xe2\x80\x9d", next);
          if (node.tag == InlineTag::Bdi && controls) add(out, "\xe2\x81\xa9", next);
          if (node.tag == InlineTag::Bdo && controls) add(out, "\xe2\x80\xac", next);
        }
      }
      std::vector<Node> nodes_;
      unsigned depth_;
  };

  /// Portable renderer's transactional construction from the bridge protocol.
  class RichTextReceiver {
    public:
      void begin() { stack_ = {{InlineTag::Span, {}, {}}}; }
      void open(std::string_view name) {
        if (stack_.empty() || stack_.size() > 256) throw std::logic_error("Invalid inline text transaction");
        stack_.push_back({parseInlineTag(name), {}, {}});
      }
      void attribute(std::string_view name, std::string_view value) {
        if (stack_.size() < 2) throw std::logic_error("No inline node");
        stack_.back().attributes.emplace_back(name, value);
      }
      void text(std::string_view value) { current().append(value); }
      void close() {
        if (stack_.size() < 2) throw std::logic_error("Invalid inline text close");
        auto top = std::move(stack_.back());
        stack_.pop_back();
        current().append(RichText::mark(top.tag, std::move(top.content), std::move(top.attributes)));
      }
      RichText finish() {
        if (stack_.size() != 1) throw std::logic_error("Incomplete inline text transaction");
        auto result = std::move(stack_.back().content);
        stack_.clear();
        return result;
      }
    private:
      struct Frame { InlineTag tag; RichText content; InlineAttributes attributes; };
      RichText& current() {
        if (stack_.empty()) throw std::logic_error("No inline text transaction");
        return stack_.back().content;
      }
      std::vector<Frame> stack_;
  };
}
