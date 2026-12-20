#include <iomanip>
#include <set>
#include <sstream>

#include "internal.h"

namespace ladybyte::resources {
  namespace {
    template <class S, class T>
    void field(S& s, T& value) {
      if constexpr (std::is_base_of_v<std::ostream, S>) {
        if constexpr (std::is_same_v<std::remove_const_t<T>, std::string>) {
          s << std::quoted(value);
        } else {
          s << value;
        }
        s << ' ';
      } else {
        if constexpr (std::is_same_v<T, std::string>) {
          s >> std::quoted(value);
        } else {
          s >> value;
        }
        check(bool(s), "Malformed catalog field");
      }
    }

    template <class S, class... T>
    void fields(S& s, T&... values) {
      (field(s, values), ...);
    }

    template <class S, class V>
    void list(S& s, V& strings) {
      size_t count = strings.size();
      field(s, count);
      if constexpr (std::is_base_of_v<std::istream, S>) {
        check(count <= 100000, "Invalid list size");
        strings.resize(count);
      }
      for (auto& value : strings) {
        field(s, value);
      }
    }

    template <class S, class P>
    void package(S& s, P& p) {
      fields(s, p.version, p.file, p.mount, p.policy, p.priority, p.optional, p.embedded, p.budget);
      list(s, p.dependencies);
    }

    template <class S, class P>
    void policy(S& s, P& p) {
      fields(s, p.load, p.unpack, p.cache, p.extractTo, p.budget);
    }
  }  // namespace

  std::string PackageCatalog::serialize() const {
    validate();
    std::ostringstream s;
    s.imbue(std::locale::classic());
    s << "LBC1\n";
    for (auto& [name, p] : packages) {
      s << "P ";
      field(s, name);
      package(s, p);
      s << '\n';
      for (auto& [key, v] : p.entries) {
        s << "R ";
        field(s, key);
        policy(s, v);
        s << '\n';
      }
    }
    for (auto& [name, g] : groups) {
      s << "G ";
      field(s, name);
      list(s, g.packages);
      list(s, g.preload);
      s << '\n';
    }
    return s.str() + "END\n";
  }

  PackageCatalog PackageCatalog::parse(std::string_view text) {
    check(text.size() <= 64ull << 20, "Catalog too large");
    std::istringstream s{std::string(text)};
    s.imbue(std::locale::classic());
    std::string tag, name;
    s >> tag;
    check(tag == "LBC1", "Invalid catalog version");
    PackageCatalog result;
    Package* current = nullptr;
    while (s >> tag && tag != "END") {
      field(s, name);
      if (tag == "P") {
        check(!result.packages.contains(name), "Duplicate package");
        current = &result.packages[name];
        package(s, *current);
      } else if (tag == "R" && current) {
        check(!current->entries.contains(name), "Duplicate resource");
        policy(s, current->entries[name]);
      } else if (tag == "G") {
        check(!result.groups.contains(name), "Duplicate group");
        auto& g = result.groups[name];
        list(s, g.packages);
        list(s, g.preload);
        current = nullptr;
      } else {
        throw ResourceError("Invalid catalog record");
      }
    }
    check(tag == "END" && !(s >> name), "Invalid catalog terminator");
    result.validate();
    return result;
  }

  void PackageCatalog::validate() const {
    std::set<std::string> files, uris, active, done;
    auto visit = [&](auto& self, const std::string& name) -> void {
      if (done.contains(name)) {
        return;
      }
      check(packages.contains(name), "Unknown dependency: " + name);
      check(active.size() < 256 && active.insert(name).second,
        "Dependency cycle or depth exceeded: " + name);
      for (auto& dep : packages.at(name).dependencies) {
        self(self, dep);
      }
      active.erase(name);
      done.insert(name);
    };
    for (auto& [name, p] : packages) {
      visit(visit, name);
      check(p.version == 1, "Unsupported package version");
      check(!name.empty() && keyOf(p.file) == p.file && files.insert(p.file).second,
        "Invalid package or duplicate output: " + p.file);
      check(prefixOf(p.mount) == p.mount, "Invalid mount: " + p.mount);
      check(p.policy == "startup" || p.policy == "manual" || p.policy == "on_demand",
        "Invalid mount_policy: " + p.policy);
      for (auto& [key, v] : p.entries) {
        check(keyOf(key) == key && normalize(p.mount + key) == p.mount + key
            && uris.insert(p.mount + key).second,
          "Resource collision: " + p.mount + key);
        check(p.policy != "manual" || v.unpack != "extract_on_startup",
          "Manual package cannot extract on startup: " + name);
        check(v.load == "preload" || v.load == "manual" || v.load == "stream"
            || v.load == "on_demand",
          "Invalid load_policy: " + v.load);
        check(v.unpack == "memory" || v.unpack == "stream" || v.unpack == "memory_mapped"
            || v.unpack == "manual" || v.unpack == "extract_on_startup"
            || v.unpack == "extract_on_mount" || v.unpack == "extract_on_demand",
          "Invalid unpack_policy: " + v.unpack);
        check(v.cache == "weak" || v.cache == "persistent" || v.cache == "none" || v.cache == "lru",
          "Invalid cache_policy: " + v.cache);
        check(prefixOf(v.extractTo) == v.extractTo, "Invalid extract_to");
      }
    }
    for (auto& output : files) {
      auto next = files.lower_bound(output + "/");
      check(next == files.end() || !next->starts_with(output + "/"),
        "Conflicting package output: " + output);
    }
    for (auto& [name, g] : groups) {
      check(!name.empty(), "Empty group name");
      for (auto& dep : g.packages) {
        visit(visit, dep);
      }
      for (auto& uri : g.preload) {
        check(uris.contains(uri), "Unknown group resource: " + uri);
      }
    }
  }
}  // namespace ladybyte::resources
