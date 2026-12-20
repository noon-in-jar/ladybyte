#pragma once
#include <cstddef>
#include <string>

/// Standalone stylesheet syntax and diagnostics.
namespace ladybyte::css {
  /// Zero-based UTF-8 byte offset and one-based line and byte column.
  struct SourceLocation {
      std::size_t offset{}, line = 1, column = 1;
      bool operator==(const SourceLocation&) const = default;
  };

  /// Half-open range in the input.
  struct SourceRange {
      SourceLocation begin, end;
  };

  struct Diagnostic {
      SourceRange range;
      std::string message;
  };
}  // namespace ladybyte::css
