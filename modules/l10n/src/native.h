#pragma once
#include <ladybyte/l10n.h>

#include <format>

namespace ladybyte::l10n::detail {
  /// Keep in sync with tools/localization.py.
  inline uint64_t identifier(const Request& r) {
    uint64_t h = 14695981039346656037ull;
    for (unsigned char c : r.domain + '\004' + r.context + '\004' + r.id) {
      h = (h ^ c) * 1099511628211ull;
    }
    return h;
  }

  inline std::string key(const Request& r) {
    return std::format("lb_{:016x}", identifier(r));
  }

  Catalog nativeCatalog(std::string domain, Locale locale, std::filesystem::path root);
}  // namespace ladybyte::l10n::detail
