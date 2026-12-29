#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <unordered_map>
#include <vector>

namespace ladybyte::core {
  /// Owned inline text tree. These nodes are not independently mounted widgets.
  enum class InlineTag { Text, Strong, Em, B, I, Code, Kbd, Samp, Small, Sub, Sup,
    Span, Br, Abbr, Bdi, Bdo, Cite, Data, Dfn, Mark, Q, S, Time, U, Var, Ins, Del, Wbr, Ruby, Rt, Rp, A };
  inline constexpr std::array<std::string_view, 32> inlineNames{
    "", "strong", "em", "b", "i", "code", "kbd", "samp", "small", "sub", "sup",
    "span", "br", "abbr", "bdi", "bdo", "cite", "data", "dfn", "mark", "q",
    "s", "time", "u", "var", "ins", "del", "wbr", "ruby", "rt", "rp", "a"};
  constexpr std::string_view inlineTagName(InlineTag tag) {
    auto i = static_cast<std::size_t>(tag);
    if (i >= inlineNames.size()) throw std::invalid_argument("Unknown inline tag");
    return inlineNames[i];
  }
  inline InlineTag parseInlineTag(std::string_view name) {
    for (std::size_t i = 1; i < inlineNames.size(); ++i)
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

  /// Link targets are host-owned navigation requests, not executable markup.
  /// Accept explicit HTTP(S), mailto, fragments and relative navigation paths.
  /// Reject whitespace, controls, backslashes, credentials and other schemes.
  inline bool safeInlineHref(std::string_view href) {
    if (href.empty() || href.starts_with("//")) return false;
    for (unsigned char ch : href) {
      if (ch <= 0x20 || ch == 0x7f || ch == '\\') return false;
    }
    const auto boundary = href.find_first_of("/?#");
    const auto colon = href.find(':');
    if (colon == href.npos || (boundary != href.npos && colon > boundary)) return true;
    std::string scheme(href.substr(0, colon));
    for (char& ch : scheme) if (ch >= 'A' && ch <= 'Z') ch += 'a' - 'A';
    auto rest = href.substr(colon + 1);
    if (scheme == "mailto") return !rest.empty() && !rest.starts_with("//");
    if (scheme != "http" && scheme != "https") return false;
    if (!rest.starts_with("//")) return false;
    rest.remove_prefix(2);
    const auto authority = rest.substr(0, rest.find_first_of("/?#"));
    return !authority.empty() && authority.find('@') == authority.npos;
  }

  struct InlineColor {
    std::uint8_t red{}, green{}, blue{}, alpha{255};
    bool operator==(const InlineColor&) const = default;
  };

  /// Computed line-height: a unitless factor inherits unchanged, whereas
  /// a length is already expressed in logical units.
  struct LineHeight {
    enum class Kind { Normal, Factor, Length };
    Kind kind{Kind::Normal};
    float value{};
    bool operator==(const LineHeight&) const = default;
  };

  struct InlineStyle {
    bool bold{}, italic{}, monospace{}, underline{}, strike{}, highlight{};
    float scale = 1, rise{};
    std::size_t link{}; // One-based anchor ordinal, zero for non-link runs.
    std::optional<InlineColor> foreground, background;
    std::optional<std::string> family;
    std::optional<bool> boldOverride, italicOverride;
    std::optional<LineHeight> lineHeight;
    // CSS can recover a positive absolute size under a zero-sized parent;
    // the relative scale alone cannot represent that relationship.
    std::optional<float> fontSize;
    bool operator==(const InlineStyle&) const = default;
  };

  using InlineAttributes = std::vector<std::pair<std::string, std::string>>;
  inline bool inlineAttributeAllowed(InlineTag tag, std::string_view name) {
    return name == "id" || name == "class" || name == "style" || name == "lang" || (tag == InlineTag::A && name == "href") ||
      (tag == InlineTag::Abbr && name == "title") ||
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
      // Postorder ranges identify the innermost retained inline node first.
      // Ordinals count non-text authored nodes in preorder; zero is the host.
      struct InlineRange {
        std::size_t ordinal{}, start{}, end{};
        bool operator==(const InlineRange&) const = default;
      };
      // Ruby row offsets are local to the independently shaped base or
      // annotation string, not to the paragraph's logical caret string.
      struct RubyInlineRange {
        std::size_t objectStart{};
        bool annotation{};
        InlineRange range;
        bool operator==(const RubyInlineRange&) const = default;
      };
      struct InlineGeometry {
        std::vector<InlineRange> outer;
        std::vector<RubyInlineRange> rubyRows;
      };
      struct Link {
        std::string href;
        std::size_t start{}, end{}; // Byte range in the shaped text with bidi controls.
        bool operator==(const Link&) const = default;
      };
      // A renderer may compute author CSS after semantic defaults. Parent is
      // the actual containing inline node (null for paragraph children).
      using Resolver = std::function<InlineStyle(const Node&, const Node*, const InlineStyle&, const InlineStyle&)>;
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
        if (tag == InlineTag::A) {
          auto href = std::ranges::find(attrs, std::string("href"), &InlineAttributes::value_type::first);
          if (href == attrs.end() || !safeInlineHref(href->second))
            throw std::invalid_argument("A requires a safe href");
          if (containsTag(children.nodes_, InlineTag::A))
            throw std::invalid_argument("Nested inline anchors are not allowed");
          if (children.plain().find_first_not_of(" \t\r\n") == std::string::npos)
            throw std::invalid_argument("A requires visible text");
        }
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
      std::vector<Run> runs(bool formattingControls = true, Resolver resolver = {}, InlineStyle initial = {}) const {
        std::vector<Run> result;
        std::size_t linkCount = 0;
        flatten(nodes_, initial, result, formattingControls, 0, linkCount, resolver, nullptr);
        return result;
      }
      std::vector<Link> links() const {
        std::vector<Link> result;
        collectLinks(nodes_, result);
        if (result.empty()) return result;
        std::size_t offset = 0;
        for (const auto& run : runs()) {
          if (run.style.link) {
            auto& link = result.at(run.style.link - 1);
            if (link.end == 0) link.start = offset;
            link.end = offset + run.text.size();
          }
          offset += run.text.size();
        }
        return result;
      }
      // Use precisely the same flattening as the text layout, including
      // generated quotes and bidi controls. Ruby keeps one atomic outer
      // caret/selection range and separate row-local authored identities.
      InlineGeometry inlineGeometry() const {
        std::unordered_map<const Node*,std::size_t> ordinals;
        auto number=[&](auto&& self,const std::vector<Node>& nodes)->void {
          for(const auto& node:nodes) {
            if(node.tag==InlineTag::Text)continue;
            const auto ordinal=ordinals.size()+1;
            ordinals.emplace(&node,ordinal);
            self(self,node.children);
          }
        };
        number(number,nodes_);
        Trace trace{ordinals};
        std::vector<Run> runs;
        std::size_t linkCount=0;
        flatten(nodes_,{},runs,true,0,linkCount,{},nullptr,&trace);
        return {std::move(trace.ranges),std::move(trace.rubyRows)};
      }
      std::vector<InlineRange> inlineRanges() const { return inlineGeometry().outer; }
      // Core Text's backing string includes each base, not its reading.
      // Preserve postorder so descendant base ownership overrides Ruby
      // and its ancestors without introducing new character attributes.
      std::vector<InlineRange> inlineBaseRanges() const {
        auto geometry=inlineGeometry();
        std::vector<InlineRange> result;
        for(const auto& row:geometry.rubyRows)if(!row.annotation)
          result.push_back({row.range.ordinal,row.objectStart+row.range.start,row.objectStart+row.range.end});
        result.insert(result.end(),geometry.outer.begin(),geometry.outer.end());
        return result;
      }
      bool hasLinks() const { return containsTag(nodes_, InlineTag::A); }
      std::string plain() const {
        std::string result;
        for (auto& run : runs(false)) result += run.text;
        return result;
      }
    private:
      static bool containsTag(const std::vector<Node>& nodes, InlineTag tag) {
        return std::ranges::any_of(nodes, [&](const Node& n) {
          return n.tag == tag || containsTag(n.children, tag);
        });
      }
      static void collectLinks(const std::vector<Node>& nodes, std::vector<Link>& links) {
        for (const auto& node : nodes) {
          if (node.tag == InlineTag::A) links.push_back({std::string(node.attribute("href"))});
          collectLinks(node.children, links);
        }
      }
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
            node.tag == InlineTag::Br || node.tag == InlineTag::Wbr || node.tag == InlineTag::A ||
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
      struct Trace {
        const std::unordered_map<const Node*,std::size_t>& ordinals;
        std::vector<InlineRange> ranges;
        std::vector<RubyInlineRange> rubyRows;
        std::size_t offset{};
        void finish(const Node& node,std::size_t start) {
          if(start!=offset)ranges.push_back({ordinals.at(&node),start,offset});
        }
      };
      static void add(std::vector<Run>& out, std::string_view text, InlineStyle style,Trace* trace=nullptr) {
        if (text.empty()) return;
        if(trace)trace->offset+=text.size();
        if (!out.empty() && !out.back().ruby && out.back().style == style) out.back().text += text;
        else out.push_back({std::string(text), style});
      }
      template<class Nodes>
      static void flatten(const Nodes& nodes, InlineStyle style,
        std::vector<Run>& out, bool controls, unsigned quoteDepth, std::size_t& linkCount, const Resolver& resolver, const Node* parent,Trace* trace=nullptr) {
        for (const auto& item : nodes) {
          const auto& node = actualNode(item);
          if (node.tag == InlineTag::Text) { add(out, node.text, style,trace); continue; }
          if (node.tag == InlineTag::Br) { add(out, "\n", style,trace); continue; }
          if (node.tag == InlineTag::Wbr) { if (controls) add(out, "\xe2\x80\x8b", style,trace); continue; }
          const auto start=trace?trace->offset:0;
          if (node.tag == InlineTag::Rt || node.tag == InlineTag::Rp)
            throw std::invalid_argument("Rt and Rp are direct children of Ruby");
          auto next = style;
          switch (node.tag) {
            case InlineTag::Strong: case InlineTag::B: next.bold = true; break;
            case InlineTag::Em: case InlineTag::I: case InlineTag::Cite: case InlineTag::Dfn: case InlineTag::Var: next.italic = true; break;
            case InlineTag::Code: case InlineTag::Kbd: case InlineTag::Samp: next.monospace = true; break;
            case InlineTag::Sub: next.rise -= .2f * next.scale; next.scale *= .75f; if(next.fontSize)*next.fontSize *= .75f; break;
            case InlineTag::Sup: next.rise += .35f * next.scale; next.scale *= .75f; if(next.fontSize)*next.fontSize *= .75f; break;
            case InlineTag::Small: next.scale *= .83f; if(next.fontSize)*next.fontSize *= .83f; break;
            case InlineTag::U: case InlineTag::Ins: next.underline = true; break;
            case InlineTag::S: case InlineTag::Del: next.strike = true; break;
            case InlineTag::Mark: next.highlight = true; break;
            case InlineTag::A: next.link = ++linkCount; next.underline = true; break;
            default: break;
          }
          next.scale = std::max(.1f, next.scale);
          if (resolver) next = resolver(node, parent, style, next);
          if (node.tag == InlineTag::Ruby) {
            for (const auto& group : rubyGroups(node.children)) {
              if (!controls || !group.annotation || group.annotation->children.empty()) {
                flatten(group.base, next, out, controls, quoteDepth, linkCount, resolver, &node,trace);
                continue;
              }
              auto ruby = std::make_shared<RubyRun>();
              // Each reading uses its own shaped UTF-8 string. A local
              // trace references the same authored ordinal map.
              std::optional<Trace> baseTrace,annotationTrace;
              if(trace) {
                baseTrace.emplace(trace->ordinals);
                annotationTrace.emplace(trace->ordinals);
              }
              flatten(group.base, next, ruby->base, controls, quoteDepth, linkCount, resolver, &node,
                baseTrace?&*baseTrace:nullptr);
              auto small = next;
              // Inherit phrasing emphasis but no outer baseline shift on the
              // annotation; its independent row is positioned above the base.
              small.scale *= .5f;
              if(small.fontSize)*small.fontSize *= .5f;
              small.rise = 0;
              if (resolver) small = resolver(*group.annotation, &node, next, small);
              flatten(group.annotation->children, small, ruby->annotation, controls, quoteDepth, linkCount, resolver, group.annotation,
                annotationTrace?&*annotationTrace:nullptr);
              if(annotationTrace)annotationTrace->finish(*group.annotation,0);
              std::string base;
              for (const auto& run : ruby->base) base += run.text;
              if (!base.empty()) {
                if(trace) {
                  for(const auto& range:baseTrace->ranges)trace->rubyRows.push_back({trace->offset,false,range});
                  for(const auto& range:annotationTrace->ranges)trace->rubyRows.push_back({trace->offset,true,range});
                  trace->offset+=base.size();
                }
                out.push_back({std::move(base), next, std::move(ruby)});
              }
            }
            if(trace)trace->finish(node,start);
            continue;
          }
          if (node.tag == InlineTag::Bdi && controls) {
            auto dir = node.attribute("dir");
            add(out, dir == "ltr" ? "\xe2\x81\xa6" : dir == "rtl" ? "\xe2\x81\xa7" : "\xe2\x81\xa8", next,trace);
          }
          if (node.tag == InlineTag::Bdo && controls)
            add(out, node.attribute("dir") == "rtl" ? "\xe2\x80\xae" : "\xe2\x80\xad", next,trace);
          if (node.tag == InlineTag::Q) add(out, quoteDepth % 2 ? "\xe2\x80\x98" : "\xe2\x80\x9c", next,trace);
          flatten(node.children, next, out, controls, quoteDepth + (node.tag == InlineTag::Q), linkCount, resolver, &node,trace);
          if (node.tag == InlineTag::Q) add(out, quoteDepth % 2 ? "\xe2\x80\x99" : "\xe2\x80\x9d", next,trace);
          if (node.tag == InlineTag::Bdi && controls) add(out, "\xe2\x81\xa9", next,trace);
          if (node.tag == InlineTag::Bdo && controls) add(out, "\xe2\x80\xac", next,trace);
          if(trace)trace->finish(node,start);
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
