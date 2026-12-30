#include <charconv>
#include <utility>
#include <stdexcept>
#include <ladybyte/css/layers.h>

#include "syntax.h"
#include <ladybyte/css/variables.h>

namespace ladybyte::css {
  namespace {
    using K = TokenKind;

    bool trivia(K k) {
      return k == K::Comment || k == K::Whitespace;
    }

    std::string keyword(std::string_view word) {
      auto name=identifierName(word);
      if(!name)return {};
      for(auto& c:*name)if(c>='A'&&c<='Z')c+='a'-'A';
      return *name;
    }

    bool important(std::string_view word) {
      constexpr std::string_view keyword = "important";
      if (word.size() != keyword.size()) {
        return false;
      }
      for (std::size_t i = 0; i < word.size(); ++i) {
        char c = word[i];
        if (c >= 'A' && c <= 'Z') {
          c += 'a' - 'A';
        }
        if (c != keyword[i]) {
          return false;
        }
      }
      return true;
    }

    struct Parser {
        const std::vector<Token>& tokens;
        std::size_t pos{};

        const Token& current() const {
          return tokens[pos];
        }

        std::size_t skip(std::size_t i) const {
          while (trivia(tokens[i].kind)) {
            ++i;
          }
          return i;
        }

        std::size_t trim(std::size_t first, std::size_t last) const {
          while (last > first && trivia(tokens[last - 1].kind)) {
            --last;
          }
          return last;
        }

        std::string text(std::size_t first, std::size_t last) const {
          first = skip(first);
          last = trim(first, last);
          if (first >= last) {
            return {};
          }
          std::string result;
          for (auto i = first; i < last; ++i) {
            result += tokens[i].text;
          }
          return result;
        }

        // Only a top-level delimiter ends a statement. Custom properties may
        // contain brace blocks in addition to functions and bracketed values.
        std::expected<void, Diagnostic> scan(bool custom) {
          std::vector<K> closers;
          while (true) {
            auto k = current().kind;
            if (closers.empty()
              && (k == K::Semicolon || k == K::End || k == K::CloseBrace
                || (k == K::OpenBrace && !custom))) {
              return {};
            }
            if (k == K::OpenParen) {
              closers.push_back(K::CloseParen);
            } else if (k == K::OpenBracket) {
              closers.push_back(K::CloseBracket);
            } else if (k == K::OpenBrace) {
              closers.push_back(K::CloseBrace);
            } else if (k == K::End || k == K::CloseBrace || k == K::CloseParen
              || k == K::CloseBracket) {
              if (closers.empty() || closers.back() != k) {
                return std::unexpected(Diagnostic{current().range, "Unbalanced component value"});
              }
              closers.pop_back();
            }
            ++pos;
          }
        }

        std::expected<Node, Diagnostic> statement(unsigned depth,bool propertyDescriptors) {
          auto first = pos;
          const auto& start = current();
          bool at = start.kind == K::AtKeyword;
          auto colon = skip(first + 1);
          bool property = start.kind == K::Identifier && tokens[colon].kind == K::Colon;
          auto scanned = scan(depth && property && (customPropertyName(start.text).has_value()||
            (propertyDescriptors&&keyword(start.text)=="initial-value")));
          if (!scanned) {
            return std::unexpected(scanned.error());
          }
          Node node{};
          node.range.begin = start.range.begin;
          node.hasBlock = current().kind == K::OpenBrace;
          if (at) {
            node.kind = NodeKind::AtRule;
            node.name = start.text.substr(1);
            // Normalize recognized import/layer keywords, including escapes.
            auto atName=keyword(node.name);
            if(atName=="import"||atName=="layer"||atName=="font-face"||atName=="scope"||atName=="property")node.name=std::move(atName);
            node.value = text(first + 1, pos);
          } else if (node.hasBlock) {
            if (first == pos) {
              return std::unexpected(Diagnostic{start.range, "Missing selector"});
            }
            node.kind = NodeKind::StyleRule;
            node.name = text(first, pos);
          } else {
            if (!depth || !property) {
              return std::unexpected(Diagnostic{start.range,
                depth ? "Expected declaration or nested rule" : "Expected rule block"});
            }
            node.kind = NodeKind::Declaration;
            node.name = start.text;
            auto end = trim(colon + 1, pos);
            if (end > colon + 1 && important(tokens[end - 1].text)) {
              auto bang = trim(colon + 1, end - 1);
              if (bang > colon + 1 && tokens[bang - 1].text == "!") {
                node.important = true;
                end = bang - 1;
              }
            }
            node.value = text(colon + 1, end);
          }
          if (node.hasBlock) {
            if (depth >= 128) {
              return std::unexpected(
                Diagnostic{current().range, "Rule nesting exceeds 128 levels"});
            }
            ++pos;
            auto children = list(depth + 1,node.kind==NodeKind::AtRule&&node.name=="property");
            if (!children) {
              return std::unexpected(children.error());
            }
            node.children = std::move(*children);
            ++pos;
          } else if (current().kind == K::Semicolon) {
            ++pos;
          }
          node.range.end = tokens[pos - 1].range.end;
          return node;
        }

        std::expected<std::vector<Node>, Diagnostic> list(unsigned depth,bool propertyDescriptors=false) {
          std::vector<Node> nodes;
          bool sawImport=false, importsClosed=false;
          while (true) {
            pos = skip(pos);
            if (current().kind == K::End) {
              if (depth) {
                return std::unexpected(Diagnostic{current().range, "Missing closing brace"});
              }
              return nodes;
            }
            if (current().kind == K::CloseBrace) {
              if (!depth) {
                return std::unexpected(Diagnostic{current().range, "Unexpected closing brace"});
              }
              return nodes;
            }
            if (current().kind == K::Semicolon) {
              ++pos;
              continue;
            }
            auto node = statement(depth,propertyDescriptors);
            if (!node) {
              return std::unexpected(node.error());
            }
            if(node->kind==NodeKind::AtRule && node->name=="import") {
              if(depth||node->hasBlock||importsClosed)
                return std::unexpected(Diagnostic{node->range,"@import must precede style rules; @layer statements may precede the import list"});
              sawImport=true;
            } else if(sawImport||node->kind!=NodeKind::AtRule||node->name!="layer"||node->hasBlock) {
              importsClosed=true;
            }
            nodes.push_back(std::move(*node));
          }
        }
    };
  }  // namespace

  std::expected<Stylesheet, Diagnostic> parse(std::string_view source) {
    auto tokens = lex(source);
    if (!tokens) {
      return std::unexpected(tokens.error());
    }
    auto parsed = detail::parseTokens(*tokens);
    if (parsed) {
      for (auto& rule : parsed->rules) {
        if (rule.kind != NodeKind::AtRule || rule.name != "import") continue;
        auto url = parseImport(rule);
        if (!url) {
          return std::unexpected(url.error());
        }
      }
    }
    return parsed;
  }

  std::expected<Stylesheet, Diagnostic> detail::parseTokens(const std::vector<Token>& tokens) {
    Parser parser{tokens};
    auto rules = parser.list(0);
    if (!rules) {
      return std::unexpected(rules.error());
    }
    return Stylesheet{{{}, tokens.back().range.end}, std::move(*rules)};
  }

  std::expected<ImportRule, Diagnostic> parseImport(const Node& d) {
    auto error=[&](std::string message) {
      return std::unexpected(Diagnostic{d.range,std::move(message)});
    };
    if(d.kind!=NodeKind::AtRule||keyword(d.name)!="import"||d.hasBlock)
      return error("Expected @import statement");
    auto parsed=lex(d.value);
    if(!parsed)return error(parsed.error().message);
    const auto& t=*parsed;
    std::size_t i=0;
    auto skip=[&]{while(trivia(t[i].kind))++i;};
    skip();
    std::string url;
    if(t[i].kind==K::String)url=t[i++].text;
    else if(t[i].kind==K::Identifier && keyword(t[i].text)=="url" &&
            t[i+1].kind==K::OpenParen) {
      i+=2;
      const auto begin=t[i-1].range.end.offset;
      while(t[i].kind!=K::End&&t[i].kind!=K::CloseParen)++i;
      if(t[i].kind!=K::CloseParen)return error("Expected closing URL parenthesis");
      url="url("+d.value.substr(begin,t[i].range.begin.offset-begin)+")";
      ++i;
    } else return error("Expected quoted import or url()");
    auto normalized=d;normalized.name="import";
    auto path=parseUrl(normalized,url);
    if(!path)return std::unexpected(path.error());
    ImportRule result{std::move(*path),std::nullopt,std::nullopt,std::nullopt};
    skip();
    if(t[i].kind==K::End)return result;
    if(t[i].kind==K::Identifier&&keyword(t[i].text)=="layer") {
      ++i;
      result.layer.emplace();
      // A function token needs adjacency. Whitespace/comments after layer
      // denote an anonymous layer followed by a media query.
      if(t[i].kind==K::OpenParen&&t[i-1].range.end.offset==t[i].range.begin.offset) {
        const auto start=t[i++].range.end.offset;
        while(t[i].kind!=K::End&&t[i].kind!=K::CloseParen)++i;
        if(t[i].kind!=K::CloseParen)return error("Expected closing layer() parenthesis");
        auto name=d.value.substr(start,t[i].range.begin.offset-start);
        try {
          LayerRegistry registry;
          (void)registry.append(Stylesheet{{},{Node{NodeKind::AtRule,{},"layer",name}}});
          auto nameTokens=lex(name);
          for(const auto& token:*nameTokens)
            if(token.kind==K::Comma)return error("layer() requires exactly one name");
        } catch(const std::invalid_argument& e) {return error(e.what());}
        *result.layer=std::move(name);++i;
      }
    }
    skip();
    if(t[i].kind==K::End)return result;
    if(t[i].kind==K::Identifier&&keyword(t[i].text)=="supports") {
      auto next=i+1;while(trivia(t[next].kind))++next;
      if(t[next].kind==K::OpenParen) {
        if(next!=i+1||t[i].range.end.offset!=t[next].range.begin.offset)
          return error("Expected adjacent supports() in @import");
        i=next+1;skip();
        const auto first=i;
        std::vector<K> closers{K::CloseParen};
        while(t[i].kind!=K::End) {
          const auto kind=t[i].kind;
          if(kind==K::OpenParen||kind==K::OpenBracket||kind==K::OpenBrace) {
            if(closers.size()>=64)return error("Import feature condition nesting limit");
            closers.push_back(kind==K::OpenParen?K::CloseParen:kind==K::OpenBracket?K::CloseBracket:K::CloseBrace);
          } else if(kind==K::CloseParen||kind==K::CloseBracket||kind==K::CloseBrace) {
            if(closers.back()!=kind)return error("Unbalanced import feature condition");
            closers.pop_back();
            if(closers.empty())break;
          }
          ++i;
        }
        if(!closers.empty()||i==first)return error("Expected nonempty supports() condition");
        auto last=i;while(last>first&&trivia(t[last-1].kind))--last;
        if(last==first)return error("Expected nonempty supports() condition");
        auto condition=d.value.substr(t[first].range.begin.offset,
          t[last-1].range.end.offset-t[first].range.begin.offset);
        auto colon=first+1;while(trivia(t[colon].kind))++colon;
        if(t[first].kind==K::Identifier&&t[colon].kind==K::Colon)
          condition="("+condition+")";
        result.supports=std::move(condition);
        ++i;skip();
      }
    }
    if(t[i].kind==K::End)return result;
    if(t[i].kind!=K::Identifier&&t[i].kind!=K::OpenParen)
      return error("Expected media query list after @import");
    // Media queries never need resource-producing functions. Keep the
    // package resource policy before expanding any imported stylesheet.
    for(std::size_t pos=i;t[pos].kind!=K::End;++pos) {
      auto kind=t[pos].kind;
      if(kind==K::AtKeyword||kind==K::OpenBrace||kind==K::CloseBrace||kind==K::Semicolon)
        return error("Invalid @import media condition");
      if(kind==K::Identifier) {
        const auto name=keyword(t[pos].text);
        if(name=="supports"||name=="layer") {
          auto next=pos+1;while(trivia(t[next].kind))++next;
          if(t[next].kind==K::OpenParen)return error("Misplaced @import condition");
        }
        if(name=="url"||name=="src"||name=="image-set"||name=="image"||name=="paint"||name=="element") {
          auto next=pos+1;while(trivia(t[next].kind))++next;
          if(t[next].kind==K::OpenParen)return error("Resource function in @import media condition");
        }
      }
    }
    result.media=d.value.substr(t[i].range.begin.offset);
    return result;
  }

  void appendImportedRules(Stylesheet& destination,const Node& at,const ImportRule& rule,
      const Stylesheet& imported) {
    // Count nested syntax as well as root rules: layered imports must not
    // disguise an exponential repeated-import graph as one block.
    std::size_t count=0;
    const auto visit=[&](auto&& self,const std::vector<Node>& nodes,unsigned depth)->void {
      if(depth>128)throw std::invalid_argument("Stylesheet import nesting limit");
      for(const auto& node:nodes) {
        if(++count>100000)throw std::invalid_argument("Stylesheet import expansion limit");
        if(!node.children.empty())self(self,node.children,depth+1);
      }
    };
    visit(visit,destination.rules,0);
    const unsigned wrappers=unsigned(rule.layer.has_value())+unsigned(rule.media.has_value())+unsigned(rule.supports.has_value());
    count+=wrappers;
    visit(visit,imported.rules,wrappers);
    if(count>100000)throw std::invalid_argument("Stylesheet import expansion limit");
    if(!wrappers) {
      destination.rules.insert(destination.rules.end(),imported.rules.begin(),imported.rules.end());
      return;
    }
    auto rules=imported.rules;
    auto wrap=[&](std::string name,const std::string& value) {
      Node wrapper{NodeKind::AtRule,at.range,std::move(name),value,false,true,
        std::move(rules),at.sourceUri};
      rules.clear();rules.push_back(std::move(wrapper));
    };
    if(rule.layer)wrap("layer",*rule.layer);
    // The condition must enclose the layer declaration itself so an
    // inactive import does not establish a layer's position in the cascade.
    if(rule.media)wrap("media",*rule.media);
    if(rule.supports)wrap("supports",*rule.supports);
    destination.rules.push_back(std::move(rules.front()));
  }

  std::expected<std::string, Diagnostic> parseUrl(const Node& d, std::string_view value) {
    auto error = [&](std::string message) {
      return std::unexpected(Diagnostic{d.range, std::move(message)});
    };
    auto trim = [&] {
      auto start = value.find_first_not_of(" \t\r\n\f");
      value = start == value.npos
        ? std::string_view{}
        : value.substr(start, value.find_last_not_of(" \t\r\n\f") - start + 1);
    };
    trim();
    bool function = value.starts_with("url(");
    if (function) {
      value.remove_prefix(4);
      trim();
    } else if (d.kind != NodeKind::AtRule || d.name != "import") {
      return error("Expected url()");
    }
    bool quoted = value.starts_with('"') || value.starts_with('\'');
    if (!quoted && !function) {
      return error("Expected quoted import or url()");
    }
    char end = quoted ? value.front() : ')';
    if (quoted) {
      value.remove_prefix(1);
    }
    std::string result;
    while (!value.empty() && value.front() != end) {
      char c = value.front();
      if (!quoted && std::string_view(" \t\r\n\f").contains(c)) {
        break;
      }
      value.remove_prefix(1);
      if (c == '\\') {
        if (value.empty()) {
          return error("Incomplete URL escape");
        }
        unsigned scalar{};
        auto [endHex, status] = std::from_chars(value.data(),
          value.data() + std::min<size_t>(6, value.size()),
          scalar,
          16);
        if (status == std::errc{}) {
          value.remove_prefix(endHex - value.data());
          if (value.starts_with("\r\n")) {
            value.remove_prefix(2);
          } else if (!value.empty() && std::string_view(" \t\r\n\f").contains(value.front())) {
            value.remove_prefix(1);
          }
          if (!scalar || scalar > 0x10ffff || (scalar >= 0xd800 && scalar <= 0xdfff)) {
            scalar = 0xfffd;
          }
          if (scalar < 128) {
            result += char(scalar);
          } else {
            int trailing = scalar < 2048 ? 1 : scalar < 65536 ? 2 : 3;
            result += char((trailing == 1      ? 0xc0
                               : trailing == 2 ? 0xe0
                                               : 0xf0)
              | (scalar >> (6 * trailing)));
            while (trailing) {
              result += char(0x80 | ((scalar >> (6 * --trailing)) & 63));
            }
          }
          continue;
        }
        c = value.front();
        value.remove_prefix(1);
        if (quoted && (c == '\n' || c == '\r' || c == '\f')) {
          if (c == '\r' && value.starts_with('\n')) {
            value.remove_prefix(1);
          }
          continue;
        }
      } else if (!quoted && (c == '(' || c == '"' || c == '\'')) {
        return error("Invalid URL character");
      }
      result += c;
    }
    if (quoted) {
      if (value.empty()) {
        return error("Unterminated URL string");
      }
      value.remove_prefix(1);
    }
    trim();
    if (function) {
      if (!value.starts_with(')')) {
        return error("Expected closing URL parenthesis");
      }
      value.remove_prefix(1);
      trim();
    }
    if (!value.empty()) {
      return error("Unsupported URL suffix or import condition");
    }
    if (result.empty()) {
      return error("Empty URL");
    }
    return result;
  }
}  // namespace ladybyte::css
