#pragma once
#include <ladybyte/css/export.h>
#include <ladybyte/css/source_location.h>

#include <expected>
#include <string_view>
#include <vector>

namespace ladybyte::css {
  enum class TokenKind {
    Whitespace,
    Comment,
    Identifier,
    AtKeyword,
    Hash,
    Number,
    Dimension,
    Percentage,
    String,
    Colon,
    Semicolon,
    Comma,
    OpenBrace,
    CloseBrace,
    OpenParen,
    CloseParen,
    OpenBracket,
    CloseBracket,
    Delimiter,
    End
  };

  struct Token {
      TokenKind kind;
      std::string_view text;
      SourceRange range;
  };

  /// Tokens borrow the source bytes. The last token marks the end of input.
  LB_CSS_API std::expected<std::vector<Token>, Diagnostic> lex(std::string_view source);
}  // namespace ladybyte::css
