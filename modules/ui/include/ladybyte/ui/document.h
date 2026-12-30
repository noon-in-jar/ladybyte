#pragma once
#include <ladybyte/ui/image_model.h>

#include <algorithm>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ladybyte::ui::document {
  enum class Kind { Title, Meta, Link, Style, Base };

  /// Nonvisual head entries; validated when assembled into a Head.
  struct Entry {
      Kind kind;
      std::string first, second, encoding;
      Entry&& name(std::string value) && { require(Kind::Meta); first = std::move(value); return std::move(*this); }
      Entry&& content(std::string value) && { require(Kind::Meta); second = std::move(value); return std::move(*this); }
      Entry&& charset(std::string value) && { require(Kind::Meta); encoding = std::move(value); return std::move(*this); }
      Entry&& rel(std::string value) && { require(Kind::Link); first = std::move(value); return std::move(*this); }
      Entry&& href(std::string value) && {
        if (kind != Kind::Base) require(Kind::Link);
        (kind == Kind::Base ? first : second) = std::move(value);
        return std::move(*this);
      }
      Entry&& text(std::string value) && {
        if (kind != Kind::Title) require(Kind::Style);
        first = std::move(value); return std::move(*this);
      }
    private:
      void require(Kind expected) const {
        if (kind != expected) throw std::invalid_argument("Invalid document metadata attribute");
      }
  };

  inline Entry Title(std::string text = {}) { return {Kind::Title, std::move(text), {}, {}}; }
  inline Entry Meta(std::string name = {}, std::string content = {}) {
    return {Kind::Meta, std::move(name), std::move(content), {}};
  }
  inline Entry Link(std::string rel = {}, std::string href = {}) {
    return {Kind::Link, std::move(rel), std::move(href), {}};
  }
  inline Entry Style(std::string css = {}) { return {Kind::Style, std::move(css), {}, {}}; }
  inline Entry Base(std::string href = {}) { return {Kind::Base, std::move(href), {}, {}}; }

  struct StyleSheet {
      bool linked;
      std::string value;
  };

  /// Resource-free runtime CSS: nested selectors, @scope, @media and @supports in
  /// component styles, plus document-global @layer and @property in Head. Escapes,
  /// resource functions and all other at-rules remain forbidden.
  /// Comments are removed for the security check only; the CSS parser
  /// still receives the original source.
  inline void validateRuntimeStyle(std::string_view source,bool allowScope=true,
                                   bool allowDocumentGroups=false) {
    if (source.contains('\0') || source.size() > 1024 * 1024)
      throw std::invalid_argument("Invalid or oversized runtime stylesheet");
    std::string text;
    char quote{};
    for (std::size_t i = 0; i < source.size(); ++i) {
      auto c = source[i];
      if (!quote && source.substr(i).starts_with("/*")) {
        const auto end = source.find("*/", i + 2);
        if (end == source.npos) throw std::invalid_argument("Unterminated CSS comment");
        i = end + 1;
        continue;
      }
      if (c=='@') {
        const auto matches=[&](std::string_view keyword,std::string_view delimiters) {
          if(quote||source.size()-i<keyword.size())return false;
          for(std::size_t n=0;n<keyword.size();++n) {
            char actual=source[i+n];
            if(actual>='A'&&actual<='Z')actual=char(actual-'A'+'a');
            if(actual!=keyword[n])return false;
          }
          auto tail=source.substr(i+keyword.size());
          return tail.empty()||tail.starts_with("/*")||delimiters.find(tail.front())!=std::string_view::npos;
        };
        bool permitted=(allowScope&&(matches("@scope"," \t\r\n\f({")||matches("@media"," \t\r\n\f({")||
          matches("@supports"," \t\r\n\f({")))||
          (allowDocumentGroups&&(matches("@layer"," \t\r\n\f{;")||
            matches("@property"," \t\r\n\f")));
        if(!permitted)throw std::invalid_argument("Use a packaged stylesheet for resource CSS");
      }
      if (c == '\'' || c == '"') {
        if (!quote) quote = c;
        else if (quote == c) quote = 0;
      }
      if (c != ' ' && c != '\t' && c != '\r' && c != '\n' && c != '\f')
        text += c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
    }
    for (auto forbidden : {"\\", "url(", "src(", "image-set(", "image(", "paint(", "element("})
      if (text.contains(forbidden)) throw std::invalid_argument("Use a packaged stylesheet for resource CSS");
  }

  /// Internal tagged source in the existing scoped stylesheet list. A URI
  /// always uses ://, so this tag cannot collide with a packaged sheet.
  inline constexpr std::string_view InlineStylePrefix = "inline-css:";
  inline bool isInlineStyleSource(std::string_view value) {
    return value.starts_with(InlineStylePrefix);
  }
  inline std::string_view inlineStyleText(std::string_view value) {
    return value.substr(InlineStylePrefix.size());
  }

  /// Document metadata belongs to the context, not its visible widget tree.
  /// URI resolution is deliberately restricted to public package resources.
  class Head {
    public:
      Head() = default;
      explicit Head(std::vector<Entry> entries) {
        bool haveBase = false, haveCharset = false;
        for (const auto& entry : entries) {
          checkText(entry.first);
          checkText(entry.second);
          checkText(entry.encoding);
          if (entry.kind != Kind::Base) continue;
          if (haveBase) throw std::invalid_argument("Duplicate document Base");
          haveBase = true;
          if (!entry.first.ends_with('/') ||
            !(entry.first.starts_with("app://") || entry.first.starts_with("builtin://")))
            throw std::invalid_argument("Base must be an app:// or builtin:// directory URI");
          detail::validateImageUri(entry.first + "resource");
          base_ = entry.first;
        }
        for (auto& entry : entries) {
          switch (entry.kind) {
            case Kind::Title:
              if (title_) throw std::invalid_argument("Duplicate document Title");
              title_ = std::move(entry.first);
              break;
            case Kind::Meta:
              if (!entry.encoding.empty()) {
                if (haveCharset || !entry.first.empty() || !entry.second.empty()
                  || lower(entry.encoding) != "utf-8")
                  throw std::invalid_argument("Only the document's UTF-8 charset is supported");
                haveCharset = true;
                break;
              }
              if (entry.first.empty() || entry.first.find_first_not_of(
                "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") != std::string::npos)
                throw std::invalid_argument("Invalid document Meta name");
              entry.first = lower(entry.first);
              if (entry.first == "viewport" || entry.first == "charset" || entry.first == "http-equiv")
                throw std::invalid_argument("Document host metadata cannot be overridden");
              if (std::ranges::any_of(meta_, [&](const auto& item) { return item.first == entry.first; }))
                throw std::invalid_argument("Duplicate document Meta name");
              meta_.emplace_back(std::move(entry.first), std::move(entry.second));
              break;
            case Kind::Link: {
              auto uri = resolve(entry.second);
              entry.first = lower(entry.first);
              if (entry.first == "stylesheet") styles_.push_back({true, std::move(uri)});
              else if (entry.first == "icon" && !icon_) icon_ = std::move(uri);
              else throw std::invalid_argument("Link supports stylesheet and one icon");
              break;
            }
            case Kind::Style:
              validateStyle(entry.first);
              styles_.push_back({false, std::move(entry.first)});
              break;
            case Kind::Base: break;
          }
        }
      }

      const auto& title() const { return title_; }
      const auto& meta() const { return meta_; }
      const auto& icon() const { return icon_; }
      const auto& styles() const { return styles_; }
      const std::string& base() const { return base_; }
      bool empty() const { return !title_ && meta_.empty() && !icon_ && styles_.empty() && base_ == "app://"; }
      std::string resolve(std::string_view reference) const {
        if (reference.empty()) throw std::invalid_argument("Empty document resource URI");
        std::string uri = reference.contains("://") ? std::string(reference) : base_ + std::string(reference);
        detail::validateImageUri(uri);
        return uri;
      }

    private:
      static void checkText(std::string_view value) {
        if (value.contains('\0') || value.size() > 1024 * 1024)
          throw std::invalid_argument("Invalid or oversized document metadata");
      }
      static std::string lower(std::string_view text) {
        std::string result(text);
        for (auto& c : result) if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
        return result;
      }
      static void validateStyle(std::string_view source) { validateRuntimeStyle(source,true,true); }

      std::optional<std::string> title_, icon_;
      std::string base_ = "app://";
      std::vector<std::pair<std::string, std::string>> meta_;
      std::vector<StyleSheet> styles_;
  };

  template <class... Entries> Head makeHead(Entries&&... entries) {
    return Head(std::vector<Entry>{std::forward<Entries>(entries)...});
  }
}

namespace ladybyte::ui::declarative {
  /// Carry a validated inline stylesheet as a scoped style source.
  inline std::string inlineStyleSource(std::string css) {
    document::validateRuntimeStyle(css);
    return std::string(document::InlineStylePrefix) + css;
  }

  using document::Title;
  using document::Meta;
  using document::Link;
  using document::Style;
  using document::Base;
  inline auto Head(auto&&... entries) {
    return document::makeHead(std::forward<decltype(entries)>(entries)...);
  }
}
