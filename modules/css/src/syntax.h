#pragma once
#include <ladybyte/css/lexer.h>
#include <ladybyte/css/parser.h>

namespace ladybyte::css::detail {
  std::expected<std::vector<Token>, Diagnostic> tokenize(std::string_view source, bool scss);
  std::expected<Stylesheet, Diagnostic> parseTokens(const std::vector<Token>& tokens);
}  // namespace ladybyte::css::detail
