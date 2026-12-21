#include <ladybyte/ui/navigation.h>

#include <charconv>
#include <set>

namespace ladybyte::ui {
  namespace {
    std::string decode(std::string_view value) {
      std::string result;
      for (size_t i = 0; i < value.size(); ++i) {
        if (value[i] != '%') {
          result += value[i];
          continue;
        }
        unsigned byte{};
        if (i + 2 >= value.size()) {
          throw std::invalid_argument("Incomplete route escape");
        }
        auto first = value.data() + i + 1;
        auto parsed = std::from_chars(first, first + 2, byte, 16);
        if (parsed.ec != std::errc{} || parsed.ptr != first + 2 || !byte) {
          throw std::invalid_argument("Invalid route escape");
        }
        result += static_cast<char>(byte);
        i += 2;
      }
      return result;
    }

    std::vector<std::string> split(std::string_view path) {
      if (!path.starts_with('/')) {
        throw std::invalid_argument("Route must start with /");
      }
      if (path.find("//") != path.npos) {
        throw std::invalid_argument("Empty route segment");
      }
      path.remove_prefix(1);
      if (path.ends_with('/')) {
        path.remove_suffix(1);
      }
      std::vector<std::string> parts;
      while (!path.empty()) {
        auto end = path.find('/');
        if (!end) {
          throw std::invalid_argument("Empty route segment");
        }
        parts.emplace_back(path.substr(0, end));
        if (end == path.npos) {
          break;
        }
        path.remove_prefix(end + 1);
      }
      return parts;
    }

    int rank(const std::string& part) {
      if (part.starts_with('*')) {
        return 1;
      }
      if (part.starts_with(':')) {
        return part.ends_with('?') ? 2 : 3;
      }
      return 4;
    }
  }  // namespace

  void Router::add(std::string pattern) {
    auto parts = split(pattern);
    std::set<std::string> names;
    for (auto& part : parts) {
      int kind = rank(part);
      if (kind == 4) {
        if (part.find_first_of("?#%") != part.npos) {
          throw std::invalid_argument("Invalid static segment: " + part);
        }
        continue;
      }
      auto name = part.substr(1, part.size() - 1 - (kind == 2));
      if ((kind <= 2 && &part != &parts.back()) || name.empty()
        || name.find_first_of("*:?#%") != name.npos || !names.insert(name).second) {
        throw std::invalid_argument("Invalid route parameter: " + part);
      }
    }
    for (auto& [previous, other] : patterns_) {
      if (std::ranges::equal(parts, other, [](auto& a, auto& b) {
            return rank(a) == rank(b) && (rank(a) != 4 || a == b);
          })) {
        throw std::invalid_argument("Ambiguous route: " + pattern);
      }
    }
    patterns_.emplace(std::move(pattern), std::move(parts));
  }

  std::optional<RouteMatch> Router::match(std::string path) const {
    auto pos = path.find('?');
    auto values = split(path.substr(0, pos));
    for (auto& value : values) {
      value = decode(value);
    }
    std::map<std::string, std::string> query;
    if (pos != path.npos) {
      auto tail = std::string_view(path).substr(pos + 1);
      while (!tail.empty()) {
        auto end = tail.find('&');
        auto pair = tail.substr(0, end);
        auto eq = pair.find('=');
        query[decode(pair.substr(0, eq))] = eq == pair.npos ? "" : decode(pair.substr(eq + 1));
        if (end == tail.npos) {
          break;
        }
        tail.remove_prefix(end + 1);
      }
    }
    std::optional<RouteMatch> best;
    std::vector<int> priority;
    for (auto& [pattern, segments] : patterns_) {
      RouteMatch result{pattern};
      std::vector<int> score;
      size_t i = 0;
      bool valid = true;
      for (auto& segment : segments) {
        int kind = rank(segment);
        score.push_back(kind);
        if (kind == 1) {
          auto& rest = result.path[segment.substr(1)];
          for (; i < values.size(); ++i) {
            if (!rest.empty()) {
              rest += '/';
            }
            rest += values[i];
          }
        } else if (i == values.size()) {
          valid = kind == 2;
          break;
        } else if (kind == 4) {
          if (segment != values[i++]) {
            valid = false;
            break;
          }
        } else {
          result.path[segment.substr(1, segment.size() - 1 - (kind == 2))] = values[i++];
        }
      }
      // A complete match outranks dropping an optional suffix.
      score.push_back(5);
      if (valid && i == values.size() && score > priority) {
        priority = score;
        best = std::move(result);
      }
    }
    if (best) {
      best->query = std::move(query);
    }
    return best;
  }
}  // namespace ladybyte::ui
