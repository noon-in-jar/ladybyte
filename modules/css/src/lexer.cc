#include "syntax.h"

namespace ladybyte::css {
  namespace {
    using K = TokenKind;

    bool digit(char c) {
      return c >= '0' && c <= '9';
    }

    bool hex(char c) {
      return digit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
    }

    bool newline(char c) {
      return c == '\r' || c == '\n' || c == '\f';
    }

    bool space(char c) {
      return newline(c) || c == ' ' || c == '\t';
    }

    bool initial(char c) {
      return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'
        || static_cast<unsigned char>(c) >= 128;
    }

    struct Lexer {
        std::string_view input;
        SourceLocation pos{};

        char peek(std::size_t n = 0) const {
          return n < input.size() - pos.offset ? input[pos.offset + n] : '\0';
        }

        bool done() const {
          return pos.offset == input.size();
        }

        void advance() {
          char c = input[pos.offset++];
          if (c == '\r' && peek() == '\n') {
            ++pos.offset;
          }
          if (newline(c)) {
            ++pos.line;
            pos.column = 1;
          } else {
            ++pos.column;
          }
        }

        bool escape(std::size_t n = 0) const {
          return peek(n) == '\\' && peek(n + 1) && !newline(peek(n + 1));
        }

        void consumeEscape() {
          advance();
          if (!hex(peek())) {
            if (!done()) {
              advance();
            }
            return;
          }
          for (int i = 0; i < 6 && hex(peek()); ++i) {
            advance();
          }
          if (space(peek())) {
            advance();
          }
        }

        bool identifier() const {
          return initial(peek()) || escape()
            || (peek() == '-' && (initial(peek(1)) || peek(1) == '-' || escape(1)));
        }

        void name() {
          while (true) {
            if (initial(peek()) || digit(peek()) || peek() == '-') {
              advance();
            } else if (escape()) {
              consumeEscape();
            } else {
              break;
            }
          }
        }

        bool number() const {
          int n = peek() == '+' || peek() == '-' ? 1 : 0;
          return digit(peek(n)) || (peek(n) == '.' && digit(peek(n + 1)));
        }

        K numeric() {
          if (peek() == '+' || peek() == '-') {
            advance();
          }
          while (digit(peek())) {
            advance();
          }
          if (peek() == '.' && digit(peek(1))) {
            advance();
            while (digit(peek())) {
              advance();
            }
          }
          if (peek() == 'e' || peek() == 'E') {
            bool sign = peek(1) == '+' || peek(1) == '-';
            if (digit(peek(sign ? 2 : 1))) {
              advance();
              if (sign) {
                advance();
              }
              while (digit(peek())) {
                advance();
              }
            }
          }
          if (identifier()) {
            name();
            return K::Dimension;
          }
          if (peek() == '%') {
            advance();
            return K::Percentage;
          }
          return K::Number;
        }

        std::expected<K, Diagnostic> next() {
          auto start = pos;
          char c = peek();
          if (space(c)) {
            while (space(peek())) {
              advance();
            }
            return K::Whitespace;
          }
          if (number()) {
            return numeric();
          }
          if (identifier()) {
            name();
            return K::Identifier;
          }
          advance();
          if (c == '/' && peek() == '*') {
            advance();
            while (!done() && !(peek() == '*' && peek(1) == '/')) {
              advance();
            }
            if (done()) {
              return std::unexpected(Diagnostic{{start, pos}, "Unterminated comment"});
            }
            advance();
            advance();
            return K::Comment;
          }
          if (c == '"' || c == '\'') {
            while (!done() && peek() != c && !newline(peek())) {
              if (peek() == '\\') {
                consumeEscape();
              } else {
                advance();
              }
            }
            if (peek() != c) {
              return std::unexpected(Diagnostic{{start, pos}, "Unterminated string"});
            }
            advance();
            return K::String;
          }
          if (c == '@' && identifier()) {
            name();
            return K::AtKeyword;
          }
          if (c == '#' && (initial(peek()) || digit(peek()) || peek() == '-' || escape())) {
            name();
            return K::Hash;
          }
          switch (c) {
            case '{':
              return K::OpenBrace;
            case '}':
              return K::CloseBrace;
            case '[':
              return K::OpenBracket;
            case ']':
              return K::CloseBracket;
            case '(':
              return K::OpenParen;
            case ')':
              return K::CloseParen;
            case ':':
              return K::Colon;
            case ';':
              return K::Semicolon;
            case ',':
              return K::Comma;
            default:
              return K::Delimiter;
          }
        }
    };
  }  // namespace

  std::expected<std::vector<Token>, Diagnostic> lex(std::string_view source) {
    return detail::tokenize(source, false);
  }

  std::expected<std::vector<Token>, Diagnostic> detail::tokenize(std::string_view source,
    bool scss) {
    Lexer lexer{source};
    std::vector<Token> tokens;
    while (!lexer.done()) {
      auto begin = lexer.pos;
      if (scss && lexer.peek() == '/' && lexer.peek(1) == '/'
        && (!begin.offset || source[begin.offset - 1] != ':')) {
        while (!lexer.done() && !newline(lexer.peek())) {
          lexer.advance();
        }
        continue;
      }
      auto kind = lexer.next();
      if (!kind) {
        return std::unexpected(kind.error());
      }
      tokens.push_back(
        {*kind, source.substr(begin.offset, lexer.pos.offset - begin.offset), {begin, lexer.pos}});
    }
    tokens.push_back({K::End, source.substr(source.size()), {lexer.pos, lexer.pos}});
    return tokens;
  }
}  // namespace ladybyte::css
