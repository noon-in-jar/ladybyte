#include <ladybyte/resources.h>

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <fstream>
#include <random>
#include <thread>

using namespace ladybyte::resources;
namespace fs = std::filesystem;

namespace {
  View view(std::string_view text) {
    return std::as_bytes(std::span(text));
  }

  struct Temp {
      fs::path path =
        fs::temp_directory_path() / ("ladybyte-" + std::to_string(std::random_device{}()));

      Temp() {
        fs::create_directories(path);
      }

      ~Temp() {
        std::error_code ec;
        fs::remove_all(path, ec);
      }
  };

  Bytes archive() {
    MemoryMount source;
    source.write("data", view("abcdefg"));
    source.write("empty", {});
    return pack({{"data", {source.open("data"), Compression::Zstd, 3, 2}},
      {"empty", {source.open("empty")}},
      {"raw", {source.open("data"), Compression::None, 0, 3}}});
  }

  PackageMount parse(Bytes bytes) {
    return PackageMount(std::make_shared<Bytes>(bytes));
  }
}  // namespace

TEST_CASE("URI normalization and containment") {
  CHECK(normalize("APP://foo//./x/../y") == "app://foo/y");
  CHECK(resolve("app://styles/a.css", "../font.otf") == "app://font.otf");
  for (auto path : {"app://../x",
         "app:///root",
         "app://a\\b",
         "app://C:/foo",
         "app://x/../../a",
         "app://NUL",
         "app://%2e%2e"}) {
    CHECK_THROWS(normalize(path));
  }
  Temp root, other;
  DirectoryMount directory(root.path, true);
  CHECK_THROWS(directory.write("../outside", {}));
#ifndef _WIN32
  fs::create_directory_symlink(other.path, root.path / "link");
  CHECK_THROWS(directory.write("link/outside", {}));
  CHECK_THROWS(directory.open("link/outside"));
  CHECK_FALSE(fs::exists(other.path / "outside"));
#endif
}

TEST_CASE("Priorities, writable directories and retained streams") {
  Temp temp;
  VirtualFileSystem vfs;
  vfs.mount("custom://", std::make_shared<DirectoryMount>(temp.path, true));
  vfs.write("custom://sub/data", view("original"));
  auto old = vfs.openStream("custom://sub/data");
  vfs.write("custom://sub/data", view("updated"));
  CHECK(old->read().size() == 8);
  auto a = std::make_shared<MemoryMount>();
  a->write("data", view("override"));
  auto id = vfs.mount("custom://sub", a, 10);
  auto b = std::make_shared<MemoryMount>();
  b->write("sub/data", view("tie"));
  auto id2 = vfs.mount("custom://", b, 10);
  CHECK(vfs.readText("custom://sub/data") == "tie");
  CHECK(vfs.files("custom://sub").size() == 1);
  vfs.unmount(id2);
  CHECK(vfs.readText("custom://sub/data") == "override");
  vfs.unmount(id);
  CHECK(vfs.readText("custom://sub/data") == "updated");
}

TEST_CASE("LBP bounds, checksum and independent frames") {
  auto data = archive();
  CHECK(data == archive());
  auto p = parse(data);
  auto stream = p.open("data");
  Bytes dst(4);
  REQUIRE(stream->readAt(1, dst) == 4);
  CHECK(std::ranges::equal(dst, view("bcde")));
  CHECK(stream->readAt(UINT64_MAX, dst) == 0);
  CHECK(stream->mapped().empty());
  CHECK(std::ranges::equal(p.open("raw")->mapped(), view("abcdefg")));
  CHECK(p.open("empty")->read().empty());
  CHECK_THROWS(stream->read(6));
  for (size_t n = 0; n < data.size(); ++n) {
    CHECK_THROWS(parse(Bytes(data.begin(), data.begin() + n)));
  }
  for (auto i : {0, 4, 6, 8, 12, 19, 27, 28}) {
    auto broken = data;
    broken[i] ^= std::byte{255};
    CHECK_THROWS(parse(broken));
  }
  data[32] ^= std::byte{1};
  auto broken = parse(data);
  CHECK_THROWS(broken.open("data")->read());
  CHECK(broken.open("raw")->read().size() == 7);
}

TEST_CASE("Catalog, ownership and policies across providers") {
  auto bundle = embeddedResources();
  auto copy = PackageCatalog::parse(bundle.catalog.serialize());
  copy.packages.at("styles").dependencies = {"audio"};
  CHECK_THROWS(copy.validate());
  ResourceManager manager;
  manager.initialize(bundle, RESOURCE_DIR);
  CHECK(manager.mounted("builtin"));
  CHECK_FALSE(manager.mounted("styles"));
  CHECK(manager.readText("builtin://icon.svg") == "<svg/>\n");
  CHECK_THROWS(manager.read("app://audio/music.ogg"));
  auto expected = manager.readText("app://styles/main.css");
  CHECK(manager.mounted("styles"));
  auto loose = std::make_shared<DirectoryMount>(SOURCE_DIR);
  auto id = manager.vfs.mount("app://", loose, 5);
  CHECK(manager.readText("app://styles/main.css") == expected);
  manager.vfs.unmount(id);
  ResourceManager embedded;
  auto& styles = bundle.catalog.packages.at("styles");
  styles.embedded = true;
  bundle.embedded["styles"] =
    memory(std::make_shared<Bytes>(DirectoryMount(RESOURCE_DIR).open(styles.file)->read()));
  embedded.initialize(bundle, RESOURCE_DIR);
  CHECK(embedded.readText("app://styles/main.css") == expected);
  manager.unmountPackage("styles");
  size_t done = 0;
  manager.preloadGroup("one", [&](size_t n, size_t) {
    done = n;
  });
  CHECK(done == 1);
  manager.mountGroup("two");
  auto song = manager.openStream("app://audio/music.ogg");
  CHECK(song->mapped().size() == 5);
  manager.unmountGroup("one");
  CHECK_FALSE(manager.mounted("audio"));
  CHECK(manager.mounted("styles"));
  CHECK(song->read().size() == 5);
  manager.unmountGroup("two");
  CHECK_FALSE(manager.mounted("styles"));
}

TEST_CASE("Materialization, leases and repair") {
  Temp temp;
  ResourceManager manager;
  manager.extractionRoot("cache://", temp.path, true);
  manager.initialize(embeddedResources(), RESOURCE_DIR);
  auto lease = manager.materialize("app://styles/main.css");
  auto file = *lease;
  auto time = fs::last_write_time(file);
  CHECK(*manager.materialize("app://styles/main.css") == file);
  CHECK(time == fs::last_write_time(file));
  std::ofstream(file) << "bad";
  auto second = manager.materialize("app://styles/main.css");
  CHECK(fs::file_size(file) > 3);
  lease.reset();
  CHECK(fs::exists(file));
  second.reset();
  CHECK_FALSE(fs::exists(file));
}

TEST_CASE("Coalesced typed loads, cancellation and eviction") {
  ResourceManager manager(4);
  manager.initialize(embeddedResources(), RESOURCE_DIR);
  std::atomic<int> calls{};
  manager.registerLoader<std::string>([&](const ResourceLoadContext& ctx) {
    ++calls;
    auto data = ctx.load<Bytes>(ctx.uri);
    return std::make_shared<std::string>(ctx.options + std::to_string(data->size()));
  });
  std::string uri = "app://styles/main.css";
  std::vector<std::future<ResourceHandle<std::string>>> requests;
  for (int i = 0; i < 20; ++i) {
    requests.push_back(manager.loadAsync<std::string>(uri));
  }
  auto handle = requests.front().get();
  for (int i = 1; i < 20; ++i) {
    CHECK(handle == requests[i].get());
  }
  CHECK(calls == 1);
  CHECK(manager.load<std::string>(uri, "other") != handle);
  manager.trim();
  CHECK(manager.load<std::string>(uri) == handle);
  manager.invalidate(uri);
  CHECK(manager.load<std::string>(uri) != handle);
  CHECK(manager.statistics().hits >= 19);
  manager.evictPackage("styles");
  CHECK(!handle->empty());
  std::stop_source stop;
  stop.request_stop();
  CHECK_THROWS(manager.loadAsync<Bytes>(uri, "", stop.get_token()).get());
}

TEST_CASE("Resource dependencies reject recursive loading") {
  ResourceManager manager;
  auto mount = std::make_shared<MemoryMount>();
  manager.vfs.mount("app://", mount);
  mount->write("a", {});
  mount->write("b", {});
  manager.registerLoader<int>([](const ResourceLoadContext& ctx) {
    return ctx.load<int>(ctx.uri.ends_with('a') ? "b" : "a");
  });
  CHECK_THROWS(manager.load<int>("app://a"));
  CHECK(manager.state("app://a", typeid(int)) == ResourceState::Failed);
}

TEST_CASE("Hot reload invalidates parent decodes and preserves live handles") {
  ResourceManager manager;
  manager.vfs.mount("dev://", std::make_shared<MemoryMount>());
  manager.vfs.write("dev://parent", {});
  manager.vfs.write("dev://value", view("one"));
  manager.registerLoader<std::string>([](const ResourceLoadContext& ctx) {
    auto data = ctx.load<Bytes>("value");
    return std::make_shared<std::string>(reinterpret_cast<const char*>(data->data()), data->size());
  });
  auto old = manager.load<std::string>("dev://parent");
  manager.vfs.write("dev://value", view("two"));
  CHECK(manager.pollChanges().size() == 1);
  CHECK(*old == "one");
  CHECK(*manager.load<std::string>("dev://parent") == "two");
}

TEST_CASE("Startup extraction, weak and persistent retention") {
  Temp temp;
  auto bundle = embeddedResources();
  auto& policy = bundle.catalog.packages.at("styles").entries.at("styles/main.css");
  policy.unpack = "extract_on_startup";
  policy.cache = "persistent";
  policy.load = "preload";
  ResourceManager manager;
  manager.extractionRoot("cache://", temp.path, true);
  manager.initialize(bundle, RESOURCE_DIR);
  CHECK(!fs::is_empty(temp.path));
  CHECK(manager.state("app://styles/main.css") == ResourceState::Ready);
  manager.evictPackage("styles");
  CHECK(manager.state("app://styles/main.css") == ResourceState::Unloaded);
  policy.unpack = "memory";
  policy.load = "on_demand";
  policy.cache = "weak";
  ResourceManager other;
  other.initialize(bundle, RESOURCE_DIR);
  std::weak_ptr<const Bytes> weak = other.read("app://styles/main.css");
  CHECK(weak.expired());
}

TEST_CASE("Lazy providers and bounded codec errors") {
  VirtualFileSystem vfs;
  int count = 0;
  vfs.mountLazy("test://sub", [&] {
    ++count;
    return std::make_shared<MemoryMount>();
  });
  CHECK_FALSE(vfs.exists("test://other"));
  CHECK(count == 0);
  vfs.write("test://sub/key", view("ok"));
  CHECK(vfs.exists("test://sub/key"));
  CHECK(count == 1);
  auto block = compress(view("test"), Compression::Zstd);
  CHECK(std::ranges::equal(decompress(block, Compression::Zstd, 4), view("test")));
  CHECK_THROWS(decompress(block, Compression::Zstd, UINT64_MAX));
  block.push_back(std::byte{});
  CHECK_THROWS(decompress(block, Compression::Zstd, 4));
}

TEST_CASE("Index checksum alone cannot authorize overflowing chunk offsets") {
  auto data = archive();
  std::uint64_t start = 0;
  for (int n = 0; n < 8; ++n) {
    start |= std::uint64_t(data[12 + n]) << (8 * n);
  }
  // The first key is data. Skip its path, path CRC, codec, length and chunk count.
  REQUIRE(start < data.size());
  auto offset = static_cast<std::size_t>(start) + 2 + 4 + 4 + 1 + 8 + 4;
  for (int byte = 0; byte < 8; ++byte) {
    data[offset + byte] = std::byte{255};
  }
  auto crc = checksum(View(data).subspan(static_cast<std::size_t>(start)));
  for (int n = 0; n < 4; ++n) {
    data[28 + n] = std::byte((crc >> (8 * n)) & 255);
  }
  CHECK_THROWS(parse(data));
}

TEST_CASE("Concurrent extraction leases protect the same verified file") {
  Temp temp;
  ResourceManager manager;
  manager.extractionRoot("cache://", temp.path, true);
  manager.initialize(embeddedResources(), RESOURCE_DIR);
  std::vector<std::future<ResourceHandle<fs::path>>> pending;
  for (int n = 0; n < 12; ++n) {
    pending.emplace_back(std::async(std::launch::async, [&] {
      return manager.materialize("app://styles/main.css");
    }));
  }
  auto first = pending.front().get();
  for (size_t n = 1; n < pending.size(); ++n) {
    CHECK(pending[n].get() == first);
  }
  CHECK(fs::file_size(*first) > 0);
}

TEST_CASE("External catalog resolves beside its file and handles optional archives") {
  Temp temp;
  DirectoryMount dir(temp.path, true);
  auto data = archive();
  dir.write("example.lbp", data);
  PackageCatalog catalog;
  auto& package = catalog.packages["example"];
  package.file = "example.lbp";
  for (auto& key : parse(data).files()) {
    package.entries[key] = {};
  }
  auto& missing = catalog.packages["optional"];
  missing.file = "missing.lbp";
  missing.optional = true;
  missing.policy = "startup";
  dir.write("resources.lbc", view(catalog.serialize()));
  ResourceManager manager;
  manager.initialize(temp.path / "resources.lbc");
  CHECK_FALSE(manager.mounted("optional"));
  CHECK(manager.readText("app://data") == "abcdefg");
  CHECK_THROWS(PackageCatalog::parse("LBC1\nP invalid"));
}

TEST_CASE("Soft limits release unreferenced decoded objects outside the cache lock") {
  ResourceManager manager;
  manager.initialize(embeddedResources(), RESOURCE_DIR);
  int destroyed = 0;
  manager.registerLoader<int>([&](const ResourceLoadContext&) {
    return ResourceHandle<int>(new int(42), [&](const int* n) {
      manager.statistics();
      ++destroyed;
      delete n;
    });
  });
  auto handle = manager.load<int>("app://styles/main.css");
  manager.setTypeBudget(typeid(int), 0);
  CHECK(destroyed == 0);
  handle.reset();
  manager.trim();
  CHECK(destroyed == 1);
}

TEST_CASE("Platform-supplied external archive uses the ordinary package manager") {
  Temp temp;
  MemoryMount source;
  source.write("image", view("from APK"));
  auto data = std::make_shared<Bytes>(pack({{"image", {source.open("image")}}}));
  Bundle bundle;
  Package package;
  package.file = "assets.lbp";
  package.policy = "startup";
  package.entries.emplace("image", Policy{});
  bundle.catalog.packages.emplace("assets", package);
  bundle.external.emplace("assets", memory(data));

  ResourceManager manager;
  manager.initialize(std::move(bundle), temp.path);
  CHECK(manager.vfs.readText("app://image") == "from APK");
  CHECK_FALSE(fs::exists(temp.path / "assets.lbp"));
}
