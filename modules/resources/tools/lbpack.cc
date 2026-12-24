#include <ladybyte/resources.h>

#include <algorithm>
#include <charconv>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <set>
#include <sstream>
#include <toml++/toml.hpp>

using namespace ladybyte::resources;
namespace fs = std::filesystem;

namespace {
  using Strings = std::vector<std::string>;
  using Table = toml::table;
  using Inputs = std::map<std::string, PackageEntry>;

  void require(bool ok, std::string message) {
    if (!ok) {
      throw ResourceError(message);
    }
  }

  // Large source trees must not require one open descriptor per resource.
  class InputFile final : public ResourceStream {
      DirectoryMount root_;
      std::string key_;
      ResourceMetadata info_;

      Stream open() const {
        auto input = root_.open(key_);
        require(bool(input), "Missing input: " + key_);
        return input;
      }

    public:
      InputFile(const DirectoryMount& root, std::string key)
        : root_(root),
          key_(std::move(key)),
          info_(open()->metadata()) {
      }

      ResourceMetadata metadata() const override {
        return info_;
      }

      size_t readAt(uint64_t offset, std::span<std::byte> destination) const override {
        auto input = open();
        auto current = input->metadata();
        require(info_.size == current.size && info_.revision == current.revision,
          "Input changed: " + key_);
        return input->readAt(offset, destination);
      }
  };

  View bytes(const std::string& value) {
    return std::as_bytes(std::span(value));
  }

  void save(DirectoryMount& out, std::string key, View value) {
    auto current = out.open(key);
    if (current && current->metadata().size == value.size()
      && std::ranges::equal(current->read(UINT64_MAX), value)) {
      return;
    }
    // Windows requires readers to close before replacing the file.
    current.reset();
    out.write(key, value);
  }

  void save(fs::path path, View data) {
    require(!path.empty(), "Expected -o output");
    path = fs::absolute(path);
    fs::create_directories(path.parent_path());
    DirectoryMount out(path.parent_path(), true);
    save(out, path.filename().string(), data);
  }

  template <class T>
  T get(const Table& table, std::string key, T fallback) {
    if (!table.contains(key)) {
      return fallback;
    }
    if constexpr (std::is_same_v<T, bool>) {
      require(table[key].is_boolean(), "Expected boolean " + key);
    } else if constexpr (std::is_integral_v<T>) {
      require(table[key].is_integer(), "Expected integer " + key);
    }
    auto result = table[key].value<T>();
    require(bool(result), "Invalid " + key);
    return *result;
  }

  std::string str(const Table& table, std::string key, std::string fallback = {}) {
    return get(table, key, fallback);
  }

  Strings strings(const Table& table, std::string key, Strings fallback = {}) {
    if (!table.contains(key)) {
      return fallback;
    }
    auto array = table[key].as_array();
    require(array != nullptr, "Expected array for " + key);
    Strings values;
    for (auto& node : *array) {
      require(node.is_string(), "Expected strings for " + key);
      values.push_back(node.as_string()->get());
    }
    return values;
  }

  std::vector<const Table*> tables(const Table& config, std::string key) {
    std::vector<const Table*> result;
    if (config.contains(key)) {
      auto array = config[key].as_array();
      require(array != nullptr, "Invalid " + key);
      for (auto& node : *array) {
        require(node.is_table(), "Expected table in " + key);
        result.push_back(node.as_table());
      }
    }
    return result;
  }

  void keys(const Table& table, std::string allowed) {
    allowed = " " + allowed + " ";
    for (auto& [key, v] : table) {
      require(!key.str().contains(' ') && allowed.contains(" " + std::string(key.str()) + " "),
        "Unknown setting: " + std::string(key.str()));
    }
  }

  uint64_t sizeOf(const Table& t, std::string key, uint64_t fallback) {
    if (!t.contains(key)) {
      return fallback;
    }
    if (t[key].is_integer()) {
      auto n = get<int64_t>(t, key, 0);
      require(n >= 0, "Negative " + key);
      return n;
    }
    auto text = str(t, key);
    std::istringstream input(text);
    uint64_t n;
    std::string unit, extra;
    require(!text.contains('-') && bool(input >> n >> unit) && !(input >> extra), "Invalid " + key);
    uint64_t scale = unit == "B" ? 1
      : unit == "KiB"            ? 1024
      : unit == "MiB"            ? 1048576
      : unit == "GiB"            ? 1073741824
                                 : 0;
    require(scale && n <= UINT64_MAX / scale, "Invalid size: " + text);
    return n * scale;
  }

  struct Settings {
      PackageEntry entry;
      Policy policy;

      void apply(const Table& t) {
        auto codec =
          str(t, "compression", entry.compression == Compression::None ? "none" : "zstd");
        require(codec == "none" || codec == "zstd", "Invalid compression: " + codec);
        entry.compression = codec == "none" ? Compression::None : Compression::Zstd;
        entry.level = get(t, "compression_level", entry.level);
        require(entry.level >= -131072 && entry.level <= 22, "Invalid compression_level");
        auto chunk = sizeOf(t, "chunk_size", entry.chunkSize);
        require(chunk && chunk <= (16 << 20), "Invalid chunk_size");
        entry.chunkSize = chunk;
        policy.load = str(t, "load_policy", policy.load);
        policy.unpack = str(t, "unpack_policy", policy.unpack);
        policy.cache = str(t, "cache_policy", policy.cache);
        policy.budget = sizeOf(t, "cache_budget", policy.budget);
        policy.extractTo = str(t, "extract_to", policy.extractTo);
        if (!policy.extractTo.ends_with('/')) {
          policy.extractTo += '/';
        }
        PackageCatalog test;
        auto& p = test.packages["test"];
        p.file = "test.lbp";
        p.entries["test"] = policy;
        test.validate();
      }
  };

  // Match path segments. A complete ** segment consumes zero or more directories.
  Strings split(const std::string& text) {
    std::istringstream input(text);
    Strings parts;
    for (std::string part; std::getline(input, part, '/');) {
      parts.push_back(part);
    }
    return parts;
  }

  bool segment(std::string_view pattern, std::string_view text) {
    size_t i = 0, j = 0, star = pattern.npos, back = 0;
    while (j < text.size()) {
      if (i < pattern.size() && (pattern[i] == '?' || pattern[i] == text[j])) {
        ++i;
        ++j;
      } else if (i < pattern.size() && pattern[i] == '*') {
        star = i++;
        back = j;
      } else if (star != pattern.npos) {
        i = star + 1;
        j = ++back;
      } else {
        return false;
      }
    }
    return pattern.find_first_not_of('*', i) == pattern.npos;
  }

  void validatePattern(const std::string& pattern) {
    require(!pattern.empty() && pattern.size() <= 4096 && !pattern.ends_with('/')
        && pattern.find_first_of("[]\\:") == pattern.npos,
      "Invalid glob: " + pattern);
    for (auto& part : split(pattern)) {
      require(!part.empty() && part != "." && part != ".."
          && (!part.contains("**") || part == "**"),
        "Invalid glob: " + pattern);
    }
  }

  bool matches(const std::string& pattern, const std::string& key) {
    auto parts = split(key);
    std::vector<bool> dp(parts.size() + 1);
    dp[0] = true;
    for (auto& p : split(pattern)) {
      if (p == "**") {
        for (size_t i = 1; i < dp.size(); ++i) {
          dp[i] = dp[i] || dp[i - 1];
        }
      } else {
        for (size_t i = parts.size(); i > 0; --i) {
          dp[i] = dp[i - 1] && segment(p, parts[i - 1]);
        }
        dp[0] = false;
      }
    }
    return dp.back();
  }

  void emit(std::ostream& out, View data) {
    out << "{";
    size_t i = 0;
    for (auto b : data) {
      if (i++ % 32 == 0) {
        out << "\n";
      }
      out << unsigned(b) << ',';
    }
    out << "0};\n";
  }

  void build(fs::path path, fs::path output, bool validate) {
    path = fs::absolute(path);
    auto config = toml::parse_file(path.string());
    keys(config, "resources defaults package rule group");
    Table empty;
    auto section = [&](std::string key) -> const Table& {
      if (!config.contains(key)) {
        return empty;
      }
      require(config[key].is_table(), "Expected [" + key + "]");
      return *config[key].as_table();
    };
    auto& resources = section("resources");
    auto& defaults = section("defaults");
    keys(resources, "root roots output deterministic");
    get(resources, "deterministic", true);
    auto roots = strings(resources, "roots", {str(resources, "root", "resources")});
    if (output.empty()) {
      output = path.parent_path() / str(resources, "output", "build/resources");
    }
    output = fs::absolute(output);
    const std::string settings = "compression compression_level chunk_size load_policy "
                                 "unpack_policy cache_policy cache_budget extract_to";
    const std::string base = settings + " mount mount_priority mount_policy";
    keys(defaults, base);
    Settings initial;
    initial.apply(defaults);
    PackageCatalog defaultsCheck;
    auto& defaultPackage = defaultsCheck.packages["defaults"];
    defaultPackage.file = "defaults.lbp";
    defaultPackage.policy = str(defaults, "mount_policy", defaultPackage.policy);
    defaultPackage.mount = normalize(str(defaults, "mount", defaultPackage.mount));
    if (!defaultPackage.mount.ends_with('/')) {
      defaultPackage.mount += '/';
    }
    defaultsCheck.validate();
    auto rules = tables(config, "rule");
    for (auto rule : rules) {
      keys(*rule, settings + " pattern package");
      validatePattern(str(*rule, "pattern"));
      Settings check;
      check.apply(*rule);
    }
    PackageCatalog catalog;
    std::ostringstream loose;
    std::map<std::string, Inputs> packages;
    std::set<std::string> reserved{"resources.cpp",
      "resources.lbc",
      "install-resources.cmake",
      ".lbpack"};
    for (auto t : tables(config, "package")) {
      keys(*t,
        base
          + " name output roots root include exclude strip_prefix prefix dependencies embed "
            "optional");
      auto name = str(*t, "name");
      require(!name.empty()
          && name.find_first_not_of(
               "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")
            == name.npos
          && !packages.contains(name),
        "Invalid or duplicate package: " + name);
      auto& inputs = packages[name];
      auto& p = catalog.packages[name];
      p.file = str(*t, "output", name + ".lbp");
      require(p.file.find_first_of(";$[]") == p.file.npos,
        "Unsupported output filename: " + p.file);
      require(!reserved.contains(split(p.file).empty() ? "" : split(p.file).front()),
        "Reserved output: " + p.file);
      p.policy = str(*t, "mount_policy", str(defaults, "mount_policy", p.policy));
      p.mount = normalize(str(*t, "mount", str(defaults, "mount", p.mount)));
      if (!p.mount.ends_with('/')) {
        p.mount += '/';
      }
      p.priority = get(*t, "mount_priority", get(defaults, "mount_priority", 0));
      p.embedded = get(*t, "embed", false);
      p.optional = get(*t, "optional", false);
      p.dependencies = strings(*t, "dependencies");
      auto settingsForPackage = initial;
      settingsForPackage.apply(*t);
      p.budget = settingsForPackage.policy.budget;
      auto include = strings(*t, "include", {"**"}), exclude = strings(*t, "exclude");
      for (auto& pattern : include) {
        validatePattern(pattern);
      }
      for (auto& pattern : exclude) {
        validatePattern(pattern);
      }
      auto strip = str(*t, "strip_prefix"), prefix = str(*t, "prefix");
      for (auto ptr : {&strip, &prefix}) {
        if (!ptr->empty()) {
          *ptr = normalize(*ptr);
          require(!ptr->empty() && !ptr->contains(':'), "Invalid prefix");
          *ptr += '/';
        }
      }
      auto directories =
        strings(*t, "roots", t->contains("root") ? Strings{str(*t, "root")} : roots);
      require(!directories.empty(), "No source roots for " + name);
      for (auto& root : directories) {
        auto folder = path.parent_path() / root;
        auto relativeOutput =
          fs::weakly_canonical(output).lexically_relative(fs::weakly_canonical(folder));
        require(relativeOutput.empty() || *relativeOutput.begin() == "..",
          "Output inside source root: " + root);
        if (p.optional && !fs::exists(folder)) {
          continue;
        }
        DirectoryMount source(folder);
        for (auto& file : source.files()) {
          auto match = [&](auto& pattern) {
            return matches(pattern, file);
          };
          if (!std::ranges::any_of(include, match) || std::ranges::any_of(exclude, match)) {
            continue;
          }
          require(file.starts_with(strip), "strip_prefix mismatch: " + file);
          auto key = prefix + file.substr(strip.size());
          auto effective = settingsForPackage;
          for (auto scope : {std::string{}, name}) {
            for (auto rule : rules) {
              if (str(*rule, "package") == scope && matches(str(*rule, "pattern"), file)) {
                effective.apply(*rule);
              }
            }
          }
          effective.entry.source = std::make_shared<InputFile>(source, file);
          require(effective.entry.source && inputs.emplace(key, effective.entry).second,
            "Resource collision: " + key);
          p.entries.emplace(key, effective.policy);
          loose << std::quoted(name) << " " << std::quoted(key) << " "
                << std::quoted(fs::absolute(folder).generic_string()) << " " << std::quoted(file)
                << "\n";
        }
      }
    }
    require(!packages.empty(), "No packages");
    for (auto t : rules) {
      if (t->contains("package")) {
        require(packages.contains(str(*t, "package")),
          "Unknown rule package: " + str(*t, "package"));
      }
    }
    for (auto t : tables(config, "group")) {
      keys(*t, "name packages preload");
      auto name = str(*t, "name");
      require(
        catalog.groups.emplace(name, ResourceGroup{strings(*t, "packages"), strings(*t, "preload")})
          .second,
        "Duplicate group: " + name);
    }
    auto manifest = catalog.serialize();
    if (validate) {
      return;
    }
    fs::create_directories(output);
    DirectoryMount out(output, true);
    std::ostringstream cpp, install;
    cpp << "#include <ladybyte/resources.h>\nnamespace ladybyte::resources {\nBundle "
           "embeddedResources(){ Bundle b;\n";
    cpp << "static const unsigned char catalog[]=";
    emit(cpp, bytes(manifest));
    cpp << "b.catalog=PackageCatalog::parse({reinterpret_cast<const "
           "char*>(catalog),sizeof(catalog)-1});\n";
    auto installFile = [&](std::string key) {
      require(key.find_first_of(";$[]") == key.npos, "Unsupported install filename");
      auto dir = fs::path(key).parent_path().generic_string();
      install << "file(INSTALL DESTINATION \"${CMAKE_INSTALL_PREFIX}/bin/resources/" << dir
              << "\" TYPE FILE FILES \"${CMAKE_CURRENT_LIST_DIR}/" << key << "\")\n";
    };
    installFile("resources.lbc");
    for (auto& [name, inputs] : packages) {
      auto& p = catalog.packages.at(name);
      if (p.optional && inputs.empty()) {
        continue;
      }
      std::ostringstream fingerprint;
      fingerprint << "LBP1\n";
      uint64_t raw = 0;
      for (auto& [key, e] : inputs) {
        auto n = e.source->metadata().size;
        raw += n;
        fingerprint << std::quoted(key) << ' ' << n << ' ' << int(e.compression) << ' ' << e.level
                    << ' ' << e.chunkSize << ' ';
        Bytes block(1 << 20);
        for (uint64_t offset = 0; offset < n;) {
          auto count = e.source->readAt(offset, block);
          require(count > 0, "Short input");
          fingerprint << checksum(View(block).first(count)) << ' ';
          offset += count;
        }
        fingerprint << '\n';
      }
      auto stamp = ".lbpack/" + name;
      auto previous = out.open(stamp);
      auto current = out.open(p.file);
      Bytes archive;
      if (current) {
        archive = current->read(UINT64_MAX);
      }
      auto signature = [&] {
        return fingerprint.str() + std::to_string(checksum(archive));
      };
      bool unchanged =
        previous && current && std::ranges::equal(previous->read(), bytes(signature()));
      if (!unchanged) {
        current.reset();
        previous.reset();
        archive = pack(inputs);
        save(out, p.file, archive);
        save(out, stamp, bytes(signature()));
      }
      std::cout << name << (unchanged ? " unchanged " : " built ") << raw << " -> "
                << archive.size() << " bytes\n";
      if (p.embedded) {
        cpp << "{ static const unsigned char data[]=";
        emit(cpp, archive);
        cpp << "auto v=std::as_bytes(std::span(data,sizeof(data)-1)); b.embedded["
            << std::quoted(name) << "]=staticMemory(v); }\n";
      } else {
        installFile(p.file);
      }
    }
    cpp << "return b;} }\n";
    save(out, ".lbpack/loose.index", bytes(loose.str()));
    save(out, "resources.cpp", bytes(cpp.str()));
    save(out, "resources.lbc", bytes(manifest));
    save(out, "install-resources.cmake", bytes(install.str()));
  }
}  // namespace

int main(int argc, char** argv) {
  try {
    require(argc >= 2,
      "Usage: lbpack build|validate|create|list|inspect|verify|extract|embed [input] [-o output] "
      "[--resource key]");
    std::string cmd = argv[1], key;
    fs::path input, output;
    for (int i = 2; i < argc; ++i) {
      std::string arg = argv[i];
      if (arg == "-o" && i + 1 < argc) {
        output = argv[++i];
      } else if (arg == "--resource" && i + 1 < argc) {
        key = argv[++i];
      } else {
        require(input.empty() && !arg.starts_with('-'), "Unexpected argument: " + arg);
        input = arg;
      }
    }
    require(key.empty() || cmd == "extract", "--resource requires extract");
    require(output.empty() || cmd == "create" || cmd == "embed" || cmd == "build"
        || cmd == "extract",
      "Unexpected -o");
    if (cmd == "validate" || cmd == "build") {
      build(input.empty() ? "resources.toml" : input, output, cmd == "validate");
      return 0;
    }
    require(!input.empty(), "Missing input");
    if (cmd == "create") {
      require(!output.empty(), "Missing -o output");
      auto relative =
        fs::weakly_canonical(fs::absolute(output)).lexically_relative(fs::canonical(input));
      require(relative.empty() || *relative.begin() == "..", "Archive output inside input tree");
      DirectoryMount dir(input);
      Inputs entries;
      for (auto& file : dir.files()) {
        entries[file].source = std::make_shared<InputFile>(dir, file);
      }
      save(output, pack(entries));
      return 0;
    }
    if (cmd == "embed") {
      auto data = DirectoryMount(fs::absolute(input).parent_path()).open(input.filename().string());
      require(bool(data), "Missing input");
      std::ostringstream cpp;
      cpp << "#include <cstddef>\nextern const unsigned char lb_data[]=";
      emit(cpp, data->read(UINT64_MAX));
      cpp << "extern const std::size_t lb_size=sizeof(lb_data)-1;\n";
      save(output, bytes(cpp.str()));
      return 0;
    }
    require(cmd == "inspect" || cmd == "list" || cmd == "verify" || cmd == "extract",
      "Unknown command: " + cmd);
    PackageMount archive(input);
    std::unique_ptr<DirectoryMount> dir;
    if (cmd == "extract") {
      require(!output.empty(), "Missing -o directory");
      fs::create_directories(output);
      dir = std::make_unique<DirectoryMount>(output, true);
    }
    if (!key.empty()) {
      key = normalize(key);
      require(bool(archive.open(key)), "Missing resource: " + key);
    }
    if (cmd == "inspect") {
      std::cout << "LBP v1 " << fs::file_size(input) << " bytes\n";
    }
    for (auto& file : archive.files()) {
      if (!key.empty() && key != file) {
        continue;
      }
      auto stream = archive.open(file);
      if (dir) {
        dir->write(file, stream->read());
      } else if (cmd == "verify") {
        Bytes block(1 << 20);
        for (uint64_t off = 0; off < stream->metadata().size;) {
          off += stream->readAt(off, block);
        }
      } else {
        std::cout << file << "\t" << stream->metadata().size << "\n";
      }
    }
    return 0;
  } catch (const std::exception& e) {
    std::cerr << "lbpack: " << e.what() << '\n';
    return 1;
  }
}
