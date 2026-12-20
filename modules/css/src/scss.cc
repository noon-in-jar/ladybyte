#include <ladybyte/css/scss.h>

#include <deque>
#include <map>
#include <utility>

#include "syntax.h"

namespace ladybyte::css {
  namespace {
    using K = TokenKind;
    using Scope = std::map<std::string_view, std::string_view>;
    using Selectors = std::vector<std::string>;

    // Repeated references and nested selector lists can multiply a small input.
    constexpr std::size_t expansionLimit = 8 * 1024 * 1024;

    bool trivia(K kind) {
      return kind == K::Comment || kind == K::Whitespace;
    }

    struct Expansion {
        std::size_t remaining = expansionLimit;
        // Keep substituted token views alive until parsing finishes.
        std::deque<std::string> values;
        std::vector<Scope> scopes{1};

        bool charge(std::size_t size) {
          if (size > remaining) {
            return false;
          }
          remaining -= size;
          return true;
        }

        std::expected<std::string_view, Diagnostic> lookup(const Token& name) {
          for (auto it = scopes.rbegin(); it != scopes.rend(); ++it) {
            auto found = it->find(name.text);
            if (found != it->end()) {
              if (!charge(found->second.size())) {
                return std::unexpected(Diagnostic{name.range, "SCSS expansion limit exceeded"});
              }
              return found->second;
            }
          }
          return std::unexpected(Diagnostic{name.range, "Undefined SCSS variable"});
        }

        std::expected<void, Diagnostic> assign(const std::vector<Token>& tokens, std::size_t& i) {
          const auto& name = tokens[i];
          ++i;
          while (trivia(tokens[i].kind)) {
            ++i;
          }
          if (tokens[i].kind != K::Colon) {
            return std::unexpected(Diagnostic{name.range, "Expected variable assignment"});
          }
          ++i;
          while (trivia(tokens[i].kind)) {
            ++i;
          }
          std::string value;
          std::vector<K> closers;
          while (tokens[i].kind != K::Semicolon) {
            auto part = tokens[i];
            if (part.kind == K::End || part.kind == K::OpenBrace || part.kind == K::CloseBrace
              || part.text == "!") {
              return std::unexpected(
                Diagnostic{part.range, "Expected simple variable value ending in semicolon"});
            }
            if (part.kind == K::OpenParen) {
              closers.push_back(K::CloseParen);
            } else if (part.kind == K::OpenBracket) {
              closers.push_back(K::CloseBracket);
            } else if (part.kind == K::CloseParen || part.kind == K::CloseBracket) {
              if (closers.empty() || closers.back() != part.kind) {
                return std::unexpected(Diagnostic{part.range, "Unbalanced variable value"});
              }
              closers.pop_back();
            }
            if (part.text == "$") {
              if (tokens[++i].kind != K::Identifier) {
                return std::unexpected(Diagnostic{part.range, "Expected variable name"});
              }
              auto ref = lookup(tokens[i]);
              if (!ref) {
                return std::unexpected(ref.error());
              }
              value += *ref;
            } else {
              value += part.text;
            }
            ++i;
          }
          if (!closers.empty()) {
            return std::unexpected(Diagnostic{name.range, "Unbalanced variable value"});
          }
          if (value.empty()) {
            return std::unexpected(Diagnostic{name.range, "Missing variable value"});
          }
          values.push_back(std::move(value));
          scopes.back()[name.text] = values.back();
          return {};
        }

        std::expected<std::vector<Token>, Diagnostic> substitute(const std::vector<Token>& tokens) {
          std::vector<Token> out;
          bool statementStart = true;
          for (std::size_t i = 0; i < tokens.size(); ++i) {
            auto token = tokens[i];
            if (token.text == "#" && tokens[i + 1].kind == K::OpenBrace) {
              return std::unexpected(Diagnostic{token.range, "SCSS interpolation is unsupported"});
            }
            if (token.kind == K::AtKeyword && token.text != "@media" && token.text != "@supports"
              && token.text != "@font-face" && token.text != "@keyframes" && token.text != "@layer"
              && token.text != "@charset") {
              return std::unexpected(Diagnostic{token.range, "Unsupported SCSS directive"});
            }
            if (token.text == "$" && tokens[i + 1].text != "=") {
              const auto& name = tokens[++i];
              if (name.kind != K::Identifier) {
                return std::unexpected(Diagnostic{token.range, "Expected variable name"});
              }
              if (statementStart) {
                auto status = assign(tokens, i);
                if (!status) {
                  return std::unexpected(status.error());
                }
                continue;
              }
              auto value = lookup(name);
              if (!value) {
                return std::unexpected(value.error());
              }
              token.range.end = name.range.end;
              token.text = *value;
            }
            if (token.kind == K::OpenBrace) {
              scopes.emplace_back();
            }
            if (token.kind == K::CloseBrace && scopes.size() > 1) {
              scopes.pop_back();
            }
            if (!trivia(token.kind)) {
              statementStart = token.kind == K::OpenBrace || token.kind == K::CloseBrace
                || token.kind == K::Semicolon;
            }
            out.push_back(token);
          }
          return out;
        }

        std::expected<Selectors, Diagnostic> selectors(const Node& rule, const Selectors& parents) {
          auto tokens = lex(rule.name);
          if (!tokens) {
            return std::unexpected(Diagnostic{rule.range, "Invalid selector"});
          }
          Selectors result;
          std::size_t first = 0;
          int depth = 0;
          for (std::size_t i = 0; i < tokens->size(); ++i) {
            auto k = (*tokens)[i].kind;
            if (k == K::OpenParen || k == K::OpenBracket) {
              ++depth;
            }
            if (k == K::CloseParen || k == K::CloseBracket) {
              --depth;
            }
            if (k != K::End && (k != K::Comma || depth)) {
              continue;
            }
            while (first < i && trivia((*tokens)[first].kind)) {
              ++first;
            }
            auto end = i;
            while (end > first && trivia((*tokens)[end - 1].kind)) {
              --end;
            }
            if (first == end) {
              return std::unexpected(Diagnostic{rule.range, "Empty selector"});
            }
            for (const auto& parent : parents) {
              std::string selector;
              bool replaced = false;
              for (auto j = first; j < end; ++j) {
                auto text = (*tokens)[j].text;
                if (text == "&") {
                  if (replaced) {
                    return std::unexpected(
                      Diagnostic{rule.range, "Multiple parent references are unsupported"});
                  }
                  if (parent.empty()) {
                    return std::unexpected(
                      Diagnostic{rule.range, "Parent selector needs a parent"});
                  }
                  text = parent;
                  replaced = true;
                }
                if (!charge(text.size())) {
                  return std::unexpected(Diagnostic{rule.range, "SCSS expansion limit exceeded"});
                }
                selector += text;
              }
              if (!parent.empty() && !replaced) {
                if (!charge(parent.size() + 1)) {
                  return std::unexpected(Diagnostic{rule.range, "SCSS expansion limit exceeded"});
                }
                selector = parent + " " + selector;
              }
              result.push_back(std::move(selector));
            }
            first = i + 1;
          }
          return result;
        }

        std::expected<void, Diagnostic>
        flatten(Node& rule, const Selectors& parents, std::vector<Node>& output) {
          if (rule.kind == NodeKind::AtRule) {
            if (!parents.front().empty()) {
              return std::unexpected(
                Diagnostic{rule.range, "Nested SCSS at-rules are unsupported"});
            }
            std::vector<Node> body;
            for (auto& child : rule.children) {
              if (child.kind == NodeKind::Declaration) {
                body.push_back(std::move(child));
              } else if (auto status = flatten(child, parents, body); !status) {
                return status;
              }
            }
            rule.children = std::move(body);
            output.push_back(std::move(rule));
            return {};
          }
          auto names = selectors(rule, parents);
          if (!names) {
            return std::unexpected(names.error());
          }
          // Keep declarations after a nested rule in a separate rule to preserve cascade order.
          bool newRule = true;
          for (auto& child : rule.children) {
            if (child.kind != NodeKind::Declaration) {
              if (auto status = flatten(child, *names, output); !status) {
                return status;
              }
              newRule = true;
              continue;
            }
            if (newRule) {
              Node block{};
              block.kind = NodeKind::StyleRule;
              block.range = rule.range;
              block.hasBlock = true;
              for (auto& name : *names) {
                if (!charge(name.size() + 2)) {
                  return std::unexpected(Diagnostic{rule.range, "SCSS expansion limit exceeded"});
                }
                if (!block.name.empty()) {
                  block.name += ", ";
                }
                block.name += name;
              }
              output.push_back(std::move(block));
              newRule = false;
            }
            output.back().children.push_back(std::move(child));
          }
          return {};
        }
    };
  }  // namespace

  std::expected<Stylesheet, Diagnostic> parseScss(std::string_view source) {
    auto tokens = detail::tokenize(source, true);
    if (!tokens) {
      return std::unexpected(tokens.error());
    }
    Expansion expansion;
    auto substituted = expansion.substitute(*tokens);
    if (!substituted) {
      return std::unexpected(substituted.error());
    }
    auto tree = detail::parseTokens(*substituted);
    if (!tree) {
      return std::unexpected(tree.error());
    }
    Stylesheet result{tree->range, {}};
    for (auto& rule : tree->rules) {
      auto status = expansion.flatten(rule, {""}, result.rules);
      if (!status) {
        return std::unexpected(status.error());
      }
    }
    return result;
  }
}  // namespace ladybyte::css
