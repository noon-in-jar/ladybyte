#include <ladybyte/css.h>

#include <algorithm>
#include <charconv>

namespace ladybyte::css {
  std::expected<animation::Easing, Diagnostic> parseTimingFunction(const Node& declaration) {
    using animation::Easing;
    using animation::Jump;
    using K = TokenKind;
    auto error = [&](std::string message) {
      return std::unexpected(Diagnostic{declaration.range, std::move(message)});
    };
    auto value = declaration.value;
    for (auto& c : value) {
      if (c >= 'A' && c <= 'Z') {
        c += 'a' - 'A';
      }
    }
    auto tokens = lex(value);
    if (!tokens) {
      return error(tokens.error().message);
    }
    std::erase_if(*tokens, [](auto& t) {
      return t.kind == K::Comment || t.kind == K::Whitespace || t.kind == K::End;
    });
    auto& t = *tokens;
    if (t.empty() || t[0].kind != K::Identifier) {
      return error("Expected timing function");
    }
    auto name = t[0].text;
    if (t.size() == 1) {
      if (name == "linear") {
        return Easing{};
      }
      if (name == "ease") {
        return Easing::ease();
      }
      if (name == "ease-in") {
        return Easing::easeIn();
      }
      if (name == "ease-out") {
        return Easing::easeOut();
      }
      if (name == "ease-in-out") {
        return Easing::easeInOut();
      }
      if (name == "step-start") {
        return *Easing::steps(1, Jump::Start);
      }
      if (name == "step-end") {
        return *Easing::steps(1);
      }
      return error("Unknown timing keyword");
    }
    if (t[1].kind != K::OpenParen || t[1].range.begin.offset != t[0].range.end.offset
      || t.back().kind != K::CloseParen) {
      return error("Expected a single timing function");
    }
    auto number = [](Token token, auto& out) {
      if (token.kind != K::Number) {
        return false;
      }
      auto text = token.text;
      if (text.starts_with('+')) {
        text.remove_prefix(1);
      }
      auto end = text.data() + text.size();
      auto [ptr, ec] = std::from_chars(text.data(), end, out);
      return ec == std::errc{} && ptr == end;
    };
    if (name == "cubic-bezier") {
      double a, b, c, d;
      if (t.size() != 10 || t[3].kind != K::Comma || t[5].kind != K::Comma || t[7].kind != K::Comma
        || !number(t[2], a) || !number(t[4], b) || !number(t[6], c) || !number(t[8], d)) {
        return error("Expected four comma-separated cubic-bezier numbers");
      }
      if (auto curve = Easing::cubicBezier(a, b, c, d)) {
        return *curve;
      }
      return error("Expected cubic-bezier x coordinates in [0,1] and finite y coordinates");
    }
    if (name == "steps") {
      int count;
      if ((t.size() != 4 && t.size() != 6) || !number(t[2], count)) {
        return error("Expected steps(integer[, position])");
      }
      Jump jump = Jump::End;
      if (t.size() == 6) {
        if (t[3].kind != K::Comma || t[4].kind != K::Identifier) {
          return error("Expected comma and step position");
        }
        auto pos = t[4].text;
        if (pos == "jump-start" || pos == "start") {
          jump = Jump::Start;
        } else if (pos == "jump-none") {
          jump = Jump::None;
        } else if (pos == "jump-both") {
          jump = Jump::Both;
        } else if (pos != "jump-end" && pos != "end") {
          return error("Unknown step position");
        }
      }
      if (auto curve = Easing::steps(count, jump)) {
        return *curve;
      }
      return error("Expected positive step count (at least two for jump-none)");
    }
    return error("Unsupported timing function");
  }
}  // namespace ladybyte::css
