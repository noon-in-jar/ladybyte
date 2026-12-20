# CSS stylesheets

The `ladybyte::css` module was written using AI. It reads stylesheet text
in memory. Parsing has no effect on a window or widget. The module does
not resolve imports, match selectors, compute the cascade or render styles.

For applying supported declarations to widgets, see [UI styles](../ui/Styles.md).

## Parse a stylesheet

```cpp
#include <ladybyte/css.h>
#include <iostream>

int main() {
  using namespace ladybyte;
  auto sheet = css::parse("button { color: red !important; }");
  if (!sheet) {
    const auto& error = sheet.error();
    auto at = error.range.begin;
    std::cerr << at.line << ',' << at.column << ' ' << error.message;
    return 1;
  }
  const auto& rule = sheet->rules.at(0);
  const auto& property = rule.children.at(0);
  std::cout << rule.name << ' ' << property.name << ' ' << property.value;
}
```

[parse](api:css::parse) returns an owning [Stylesheet](api:css::Stylesheet)
or the first [Diagnostic](api:css::Diagnostic). Iterate the root rules and
each [Node](api:css::Node)'s children in source order. Repeated properties
stay separate.

| Node kind | name | value | Other fields |
| --- | --- | --- | --- |
| StyleRule | Selector text | Empty | Children include declarations and nested rules |
| AtRule | Keyword without the leading @ | Prelude | hasBlock distinguishes an empty block from a statement |
| Declaration | Property name | Value without the priority marker | important records the priority |

The parser checks structural syntax, including balanced delimiters and
quoted strings. It keeps selectors and values as text, without checking
property grammars or browser validity. Nesting is limited to 128 rule blocks.

## Tokens and source positions

[lex](api:css::lex) returns [tokens](api:css::Token) including whitespace,
block comments and a final End token. Keep the source alive and unchanged
while reading token text. Escapes retain their original spelling. Functions
and URLs use identifiers and separate punctuation tokens. This is a
structural subset of [CSS Syntax](https://www.w3.org/TR/css-syntax-3/).

A [SourceRange](api:css::SourceRange) includes its beginning and excludes
its end. [SourceLocation](api:css::SourceLocation) counts UTF-8 bytes from
offset zero. Lines and byte columns start at one. CRLF counts as one line
break. A tab occupies one byte column.

## Convert SCSS directly to the CSS tree

```cpp
auto result = ladybyte::css::parseScss(R"(
  $ink: navy;
  .toolbar {
    button { color: $ink; }
    &:hover { color: white; }
  }
)");
```

[parseScss](api:css::parseScss) produces two sibling rules,
`.toolbar button` and `.toolbar:hover`. The first declaration has the
value `navy`. Expanded nodes retain ranges in the original SCSS.
No intermediate CSS file or compiler is involved.

Use brace-based SCSS with simple semicolon-terminated variable assignments,
block-local shadowing, line comments, descendant nesting and a single
parent selector per selector. Keep variable values simple. Substitution
operates on unquoted references. Selector lists expand across parents.
Declarations following nested rules start a new rule to preserve order.
Expansion uses an 8 MiB cumulative budget for substitutions and selector text.

Full Sass evaluation is deferred. Indented Sass, interpolation, mixins,
module loading, control flow, arithmetic evaluation and at-rule bubbling
are outside this subset. Supported top-level directives are `@media`,
`@supports`, `@font-face`, `@keyframes`, `@layer` and `@charset`.
Unknown directives and undefined variables produce diagnostics. Other
unsupported expressions may remain literal text. Successful parsing does
not guarantee Sass compatibility.

## URLs and imports

`css::parseUrl(declaration, value)` decodes a CSS URL function or quoted
import string, including escaped characters and hexadecimal escapes. It
returns the raw reference or a diagnostic. Top-level imports must come
before other rules. Use the [asset adapter](../ui/ExternalStyles.md) to
resolve virtual URIs, load imports and attach rules. Relative URLs in
custom properties use the consuming declaration's base as described in
[CSS Variables](https://www.w3.org/TR/css-variables-1/). See also the
[CSS import rule](https://www.w3.org/TR/css-cascade-5/#at-import).
