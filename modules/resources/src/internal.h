#pragma once
#include <ladybyte/resources.h>

namespace ladybyte::resources {
  Stream disk(const std::filesystem::path& path);

  inline void check(bool valid, std::string message) {
    if (!valid) {
      throw ResourceError(message);
    }
  }

  inline std::string keyOf(std::string key) {
    key = normalize(key);
    check(!key.empty() && !key.contains(':'), "Invalid resource key: " + key);
    return key;
  }

  inline std::string prefixOf(std::string uri) {
    uri = normalize(uri);
    check(uri.contains("://"), "Expected virtual URI: " + uri);
    if (!uri.ends_with('/')) {
      uri += '/';
    }
    return uri;
  }
}  // namespace ladybyte::resources
