#include <utility>

#include "syntax.h"

namespace ladybyte::css {
  namespace {
    using K = TokenKind;

    bool trivia(K k) {
      return k == K::Comment || k == K::Whitespace;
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

        std::expected<Node, Diagnostic> statement(unsigned depth) {
          auto first = pos;
          const auto& start = current();
          bool at = start.kind == K::AtKeyword;
          auto colon = skip(first + 1);
          bool property = start.kind == K::Identifier && tokens[colon].kind == K::Colon;
          auto scanned = scan(depth && property && start.text.starts_with("--"));
          if (!scanned) {
            return std::unexpected(scanned.error());
          }
          Node node{};
          node.range.begin = start.range.begin;
          node.hasBlock = current().kind == K::OpenBrace;
          if (at) {
            node.kind = NodeKind::AtRule;
            node.name = start.text.substr(1);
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
            auto children = list(depth + 1);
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

        std::expected<std::vector<Node>, Diagnostic> list(unsigned depth) {
          std::vector<Node> nodes;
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
            auto node = statement(depth);
            if (!node) {
              return std::unexpected(node.error());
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
    return detail::parseTokens(*tokens);
  }

  std::expected<Stylesheet, Diagnostic> detail::parseTokens(const std::vector<Token>& tokens) {
    Parser parser{tokens};
    auto rules = parser.list(0);
    if (!rules) {
      return std::unexpected(rules.error());
    }
    return Stylesheet{{{}, tokens.back().range.end}, std::move(*rules)};
  }
}  // namespace ladybyte::css
