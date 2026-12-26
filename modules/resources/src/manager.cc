#include <algorithm>
#include <condition_variable>
#include <deque>
#include <fstream>
#include <iomanip>
#include <set>
#include <thread>
#include <tuple>

#include "internal.h"

namespace ladybyte::resources {
  namespace fs = std::filesystem;

  namespace {
    using Key = std::tuple<std::string, std::type_index, std::string, uint64_t>;
    thread_local std::vector<std::pair<ResourceManager*, Key>> decoding;

    struct Root {
        DirectoryMount directory;
        bool temporary;
    };

    // Serialize the last lease's cleanup with acquisition of a new lease.
    struct LeaseState {
        std::mutex mutex;
        uint64_t generation{};
    };

    struct Materialized {
        std::shared_ptr<LeaseState> state;
        uint64_t generation{};
        fs::path path;
        std::shared_ptr<DirectoryMount> cleanup;
        std::string key;

        ~Materialized() {
          if (cleanup) {
            try {
              std::lock_guard lock(state->mutex);
              if (generation == state->generation) {
                cleanup->remove(key);
              }
            } catch (const std::exception&) { /* Best-effort cleanup at final release. */
            }
          }
        }
    };
  }  // namespace

  struct ResourceManager::Impl {
      ResourceManager& manager;
      std::recursive_mutex mounts;
      Bundle bundle;
      fs::path base;
      std::map<std::string, std::string> owners;
      std::map<std::string, MountHandle> mounted;
      std::set<std::string> explicitMounts, activeGroups;
      std::map<std::string, std::map<std::string, ResourceHandle<Bytes>>> pins;
      std::map<std::string, Root> roots;
      std::map<fs::path, std::weak_ptr<Materialized>> extracted;
      std::map<fs::path, std::shared_ptr<LeaseState>> leases;
      std::map<std::string, ResourceHandle<fs::path>> paths;
      std::mutex mutex;

      struct Loader {
          Decoder decode;
          std::function<size_t(Value)> measure;
      };

      struct Item {
          std::weak_ptr<const void> weak;
          Value strong;
          std::shared_future<Value> flight;
          std::string package;
          bool lru{};
          uint64_t used{}, size{};
          ResourceState state{};
      };

      std::map<Key, std::shared_ptr<Item>> items;
      std::map<Key, std::set<Key>> edges;
      std::map<std::type_index, Loader> loaders;
      std::map<std::type_index, uint64_t> typeBudgets;
      uint64_t budget = 256ull << 20, tick{}, hits{}, misses{};
      std::mutex queueMutex;
      std::condition_variable_any wake;
      using Request = std::tuple<std::string, std::type_index, std::string>;
      std::map<Request, size_t> queued;
      std::deque<std::function<void()>> queue;
      std::vector<std::jthread> workers;

      explicit Impl(ResourceManager& owner, size_t count)
        : manager(owner) {
        check(count > 0 && count <= 256, "Invalid concurrency");
        for (size_t i = 0; i < count; ++i) {
          workers.emplace_back([this](std::stop_token token) {
            for (;;) {
              std::unique_lock lock(queueMutex);
              if (!wake.wait(lock, token, [&] {
                    return !queue.empty();
                  })) {
                return;
              }
              auto job = std::move(queue.front());
              queue.pop_front();
              lock.unlock();
              job();
            }
          });
        }
      }

      Package& package(const std::string& name) {
        check(bundle.catalog.packages.contains(name), "Unknown package: " + name);
        return bundle.catalog.packages.at(name);
      }

      Policy policy(const std::string& uri) {
        if (!owners.contains(uri)) {
          return {};
        }
        auto& p = package(owners.at(uri));
        return p.entries.at(uri.substr(p.mount.size()));
      }

      void mount(const std::string& name, bool manual) {
        if (mounted.contains(name)) {
          return;
        }
        auto& p = package(name);
        if (p.optional && p.entries.empty()) {
          return;
        }
        check(manual || p.policy != "manual", "Explicit mount required: " + name);
        for (auto& dep : p.dependencies) {
          mount(dep, manual);
          check(mounted.contains(dep), "Unavailable dependency: " + dep);
        }
        std::shared_ptr<Mount> provider;
        if (bundle.loose.contains(name)) {
          provider = bundle.loose.at(name);
        } else if (p.embedded) {
          if (p.optional && !bundle.embedded.contains(name)) {
            return;
          }
          check(bundle.embedded.contains(name), "Missing embedded package: " + name);
          provider = std::make_shared<PackageMount>(bundle.embedded.at(name));
        } else {
          auto supplied = bundle.external.find(name);
          auto stream = supplied != bundle.external.end()
            ? supplied->second : DirectoryMount(base).open(p.file);
          if (!stream && p.optional) {
            return;
          }
          check(bool(stream), "Missing package: " + p.file);
          provider = std::make_shared<PackageMount>(stream);
        }
        check(provider->files().size() == p.entries.size(), "Package index differs from catalog");
        for (auto& [key, v] : p.entries) {
          check(bool(provider->open(key)), "Missing catalog entry: " + key);
        }
        mounted[name] = manager.vfs.mount(p.mount, provider, p.priority);
        try {
          for (auto& [key, v] : p.entries) {
            if (v.unpack == "extract_on_mount") {
              paths[p.mount + key] = manager.materialize(p.mount + key);
            }
          }
        } catch (...) {
          manager.vfs.unmount(mounted.at(name));
          mounted.erase(name);
          throw;
        }
      }

      std::set<std::string> required() {
        std::set<std::string> keep;
        auto add = [&](auto& self, const std::string& name) -> void {
          if (keep.insert(name).second) {
            for (auto& dep : package(name).dependencies) {
              self(self, dep);
            }
          }
        };
        for (auto& name : explicitMounts) {
          add(add, name);
        }
        for (auto& name : activeGroups) {
          auto& group = bundle.catalog.groups.at(name);
          for (auto& p : group.packages) {
            add(add, p);
          }
          for (auto& uri : group.preload) {
            add(add, owners.at(uri));
          }
        }
        return keep;
      }

      void release() {
        auto keep = required();
        for (auto it = mounted.begin(); it != mounted.end();) {
          if (keep.contains(it->first)) {
            ++it;
            continue;
          }
          auto name = it->first;
          manager.vfs.unmount(it->second);
          it = mounted.erase(it);
          manager.evictPackage(name);
          for (auto& [key, v] : package(name).entries) {
            paths.erase(package(name).mount + key);
          }
        }
      }

      void preload(const std::string& pin,
        std::set<std::string> uris,
        Progress progress,
        std::stop_token stop) {
        size_t done = 0;
        if (progress) {
          progress(0, uris.size());
        }
        for (auto& uri : uris) {
          if (stop.stop_requested()) {
            throw ResourceError("Cancelled");
          }
          auto value = manager.read(uri);
          {
            std::lock_guard lock(mounts);
            pins[pin][uri] = value;
          }
          if (progress) {
            progress(++done, uris.size());
          }
        }
      }

      // Hand off evicted handles for destruction after releasing the cache mutex.
      void trim(std::vector<Value>& retired,
        uint64_t limit,
        const std::string* packageName = nullptr,
        const std::type_index* type = nullptr) {
        uint64_t total = 0;
        std::vector<Item*> order;
        for (auto& [key, item] : items) {
          if (!item->strong || !item->lru || (packageName && item->package != *packageName)
            || (type && std::get<1>(key) != *type)) {
            continue;
          }
          total += item->size;
          if (item->strong.use_count() == 1) {
            order.push_back(item.get());
          }
        }
        std::sort(order.begin(), order.end(), [](auto a, auto b) {
          return a->used < b->used;
        });
        for (auto item : order) {
          if (total <= limit) {
            break;
          }
          total -= item->size;
          retired.push_back(std::move(item->strong));
        }
      }
  };

  ResourceManager::ResourceManager(size_t count)
    : impl_(std::make_unique<Impl>(*this, count)) {
    registerLoader<Bytes>(
      [](const ResourceLoadContext& ctx) {
        if (ctx.policy.unpack == "memory_mapped") {
          check(ctx.stream->metadata().size <= 512ull << 20, "Resource too large for full read");
          auto view = ctx.stream->mapped();
          if (!view.empty()) {
            return std::make_shared<Bytes>(view.begin(), view.end());
          }
        }
        return std::make_shared<Bytes>(ctx.stream->read());
      },
      [](auto& data) {
        return data.size();
      });
  }

  ResourceManager::~ResourceManager() {
    impl_->workers.clear();
  }

  void ResourceManager::enqueue(std::string uri,
    std::type_index type,
    std::string options,
    std::function<void()> job) {
    auto& i = *impl_;
    Impl::Request key{uri, type, options};
    std::lock_guard lock(i.queueMutex);
    ++i.queued[key];
    i.queue.push_back([&i, key, job = std::move(job)] {
      {
        std::lock_guard lock(i.queueMutex);
        if (!--i.queued.at(key)) {
          i.queued.erase(key);
        }
      }
      job();
    });
    i.wake.notify_one();
  }

  void ResourceManager::initialize(const fs::path& path) {
    auto data = disk(path)->read(64 << 20);
    initialize(
      {PackageCatalog::parse({reinterpret_cast<const char*>(data.data()), data.size()}), {}},
      fs::absolute(path).parent_path());
  }

  void ResourceManager::initialize(Bundle bundle, fs::path base) {
    auto& i = *impl_;
    std::lock_guard lock(i.mounts);
    check(i.bundle.catalog.packages.empty() && base.is_absolute(),
      "Already initialized or relative base");
    bundle.catalog.validate();
    i.base = base;
    i.bundle = std::move(bundle);
    for (auto& [name, p] : i.bundle.catalog.packages) {
      for (auto& [key, v] : p.entries) {
        i.owners.emplace(p.mount + key, name);
      }
    }
    for (auto& [name, p] : i.bundle.catalog.packages) {
      if (p.policy == "startup") {
        i.mount(name, false);
        i.explicitMounts.insert(name);
      }
    }
    for (auto& [name, p] : i.bundle.catalog.packages) {
      if (p.policy != "manual") {
        for (auto& [key, v] : p.entries) {
          auto uri = p.mount + key;
          if (v.unpack == "extract_on_startup" || v.load == "preload") {
            i.mount(name, false);
            if (!mounted(name)) {
              continue;
            }
            i.explicitMounts.insert(name);
            if (v.unpack == "extract_on_startup") {
              i.paths[uri] = materialize(uri);
            }
            if (v.load == "preload") {
              i.pins["p/" + name][uri] = read(uri);
            }
          }
        }
      }
    }
  }

  void ResourceManager::mountPackage(std::string name) {
    auto& i = *impl_;
    std::lock_guard lock(i.mounts);
    i.mount(name, true);
    i.explicitMounts.insert(name);
  }

  void ResourceManager::unmountPackage(std::string name) {
    auto& i = *impl_;
    std::lock_guard lock(i.mounts);
    i.package(name);
    i.explicitMounts.erase(name);
    i.release();
  }

  bool ResourceManager::mounted(std::string name) const {
    std::lock_guard lock(impl_->mounts);
    return impl_->mounted.contains(name);
  }

  ResourceGroup ResourceManager::group(std::string name) const {
    std::lock_guard lock(impl_->mounts);
    auto& groups = impl_->bundle.catalog.groups;
    check(groups.contains(name), "Missing group: " + name);
    return groups.at(name);
  }

  void ResourceManager::mountGroup(std::string name) {
    auto& i = *impl_;
    std::lock_guard lock(i.mounts);
    auto g = group(name);
    for (auto& p : g.packages) {
      i.mount(p, true);
    }
    for (auto& uri : g.preload) {
      i.mount(i.owners.at(uri), true);
    }
    i.activeGroups.insert(name);
  }

  void ResourceManager::unmountGroup(std::string name) {
    auto& i = *impl_;
    std::lock_guard lock(i.mounts);
    group(name);
    i.activeGroups.erase(name);
    i.pins.erase("g/" + name);
    i.release();
  }

  void ResourceManager::preloadPackage(std::string name, Progress progress, std::stop_token stop) {
    auto& i = *impl_;
    std::set<std::string> uris;
    {
      std::lock_guard lock(i.mounts);
      i.mount(name, false);
      i.explicitMounts.insert(name);
      auto& p = i.package(name);
      if (mounted(name)) {
        for (auto& [key, v] : p.entries) {
          if (v.load != "manual" && v.load != "stream") {
            uris.insert(p.mount + key);
          }
        }
      }
    }
    i.preload("p/" + name, uris, progress, stop);
  }

  void ResourceManager::preloadGroup(std::string name, Progress progress, std::stop_token stop) {
    auto& i = *impl_;
    std::set<std::string> uris;
    {
      std::lock_guard lock(i.mounts);
      mountGroup(name);
      auto g = group(name);
      uris.insert(g.preload.begin(), g.preload.end());
      for (auto& pkg : g.packages) {
        if (mounted(pkg)) {
          auto& p = i.package(pkg);
          for (auto& [key, v] : p.entries) {
            if (v.load == "preload") {
              uris.insert(p.mount + key);
            }
          }
        }
      }
    }
    i.preload("g/" + name, uris, progress, stop);
  }

  Policy ResourceManager::policy(std::string uri) const {
    std::lock_guard lock(impl_->mounts);
    return impl_->policy(normalize(uri));
  }

  Stream ResourceManager::openStream(std::string uri) {
    uri = normalize(uri);
    auto& i = *impl_;
    std::lock_guard lock(i.mounts);
    if (i.owners.contains(uri)) {
      auto& name = i.owners.at(uri);
      if (!mounted(name) && i.package(name).policy == "on_demand") {
        i.mount(name, false);
        i.explicitMounts.insert(name);
      }
    }
    auto result = vfs.openStream(uri);
    check(bool(result), "Unavailable resource: " + uri);
    return result;
  }

  ResourceHandle<Bytes> ResourceManager::read(std::string uri) {
    return load<Bytes>(uri);
  }

  std::string ResourceManager::readText(std::string uri) {
    auto data = read(uri);
    return {reinterpret_cast<const char*>(data->data()), data->size()};
  }

  void ResourceManager::registerDecoder(std::type_index type,
    Decoder decode,
    std::function<size_t(Value)> measure) {
    std::lock_guard lock(impl_->mutex);
    check(decode && measure && impl_->loaders.emplace(type, Impl::Loader{decode, measure}).second,
      "Invalid or duplicate loader");
  }

  ResourceManager::Value
  ResourceManager::fetch(std::type_index type, std::string uri, std::string options) {
    auto& i = *impl_;
    uri = normalize(uri);
    auto stream = openStream(uri);
    Policy policy;
    std::string package;
    uint64_t budget = UINT64_MAX;
    {
      std::lock_guard lock(i.mounts);
      policy = i.policy(uri);
      if (i.owners.contains(uri)) {
        package = i.owners.at(uri);
        budget = i.package(package).budget;
      }
    }
    Key key{uri, type, options, stream->metadata().revision};
    std::vector<Value> retired;
    std::unique_lock lock(i.mutex);
    check(i.loaders.contains(type), "Unregistered resource type");
    auto loader = i.loaders.at(type);
    check(decoding.size() < 256, "Resource dependency depth exceeded");
    if (!decoding.empty() && decoding.back().first == this) {
      auto& parent = decoding.back().second;
      std::set<Key> seen;
      auto visit = [&](auto& self, const Key& child) -> void {
        check(child != parent, "Resource cycle: " + uri);
        if (!seen.insert(child).second) {
          return;
        }
        if (i.edges.contains(child)) {
          for (auto& next : i.edges.at(child)) {
            self(self, next);
          }
        }
      };
      visit(visit, key);
      i.edges[parent].insert(key);
    }
    auto& slot = i.items[key];
    if (!slot) {
      slot = std::make_shared<Impl::Item>();
    }
    auto item = slot;
    item->used = ++i.tick;
    if (auto value = item->weak.lock()) {
      ++i.hits;
      return value;
    }
    if (item->flight.valid()) {
      auto flight = item->flight;
      ++i.hits;
      lock.unlock();
      return flight.get();
    }
    // A retry or an expired weak handle can discover a different dependency set.
    i.edges.erase(key);
    std::promise<Value> promise;
    item->flight = promise.get_future().share();
    item->state = ResourceState::Loading;
    item->package = package;
    ++i.misses;
    lock.unlock();
    decoding.emplace_back(this, key);
    try {
      auto value = loader.decode({*this, uri, options, stream, policy});
      check(bool(value), "Loader returned null: " + uri);
      auto size = loader.measure(value);
      lock.lock();
      item->size = size;
      if (policy.cache != "none") {
        item->weak = value;
      }
      item->lru = policy.cache == "lru";
      if (policy.cache == "persistent" || item->lru) {
        item->strong = value;
      }
      item->state = ResourceState::Ready;
      i.trim(retired, i.budget);
      i.trim(retired, std::min(policy.budget, budget), &package);
      if (i.typeBudgets.contains(type)) {
        i.trim(retired, i.typeBudgets.at(type), nullptr, &type);
      }
      promise.set_value(value);
      item->flight = {};
      decoding.pop_back();
      return value;
    } catch (...) {
      decoding.pop_back();
      if (!lock.owns_lock()) {
        lock.lock();
      }
      item->state = ResourceState::Failed;
      promise.set_exception(std::current_exception());
      item->flight = {};
      throw;
    }
  }

  std::vector<std::string> ResourceManager::pollChanges() {
    std::map<std::string, std::set<uint64_t>> revisions;
    {
      std::lock_guard lock(impl_->mutex);
      for (auto& [key, item] : impl_->items) {
        revisions[std::get<0>(key)].insert(std::get<3>(key));
      }
    }
    std::vector<std::string> changed;
    for (auto& [uri, seen] : revisions) {
      auto stream = vfs.openStream(uri);
      if (!stream || seen.size() != 1 || !seen.contains(stream->metadata().revision)) {
        invalidate(uri);
        changed.push_back(uri);
      }
    }
    return changed;
  }

  void ResourceManager::invalidate(std::string uri) {
    uri = normalize(uri);
    auto& i = *impl_;
    std::vector<std::shared_ptr<Impl::Item>> retired;
    std::lock_guard mounts(i.mounts);
    std::lock_guard lock(i.mutex);
    std::set<std::string> dirty{uri};
    bool changed = true;
    while (changed) {
      changed = false;
      for (auto& [parent, children] : i.edges) {
        for (auto& child : children) {
          if (dirty.contains(std::get<0>(child))) {
            changed |= dirty.insert(std::get<0>(parent)).second;
          }
        }
      }
    }
    for (auto& [name, map] : i.pins) {
      for (auto& path : dirty) {
        map.erase(path);
      }
    }
    auto stale = [&](auto& pair) {
      return dirty.contains(std::get<0>(pair.first));
    };
    std::erase_if(i.items, [&](auto& pair) {
      if (!stale(pair)) {
        return false;
      }
      retired.push_back(pair.second);
      return true;
    });
    std::erase_if(i.edges, stale);
  }

  void ResourceManager::evictPackage(std::string name) {
    auto& i = *impl_;
    std::lock_guard lock(i.mounts);
    auto& p = i.package(name);
    for (auto& [key, v] : p.entries) {
      invalidate(p.mount + key);
    }
  }

  void ResourceManager::trim(uint64_t budget) {
    std::vector<Value> retired;
    std::lock_guard lock(impl_->mutex);
    impl_->trim(retired, budget);
  }

  void ResourceManager::setBudget(uint64_t bytes) {
    std::vector<Value> retired;
    std::lock_guard lock(impl_->mutex);
    impl_->budget = bytes;
    impl_->trim(retired, bytes);
  }

  void ResourceManager::setTypeBudget(std::type_index type, uint64_t bytes) {
    std::vector<Value> retired;
    std::lock_guard lock(impl_->mutex);
    impl_->typeBudgets[type] = bytes;
    impl_->trim(retired, bytes, nullptr, &type);
  }

  CacheStats ResourceManager::statistics() const {
    auto& i = *impl_;
    std::lock_guard lock(i.mutex);
    CacheStats stats{0, 0, i.hits, i.misses};
    for (auto& [key, item] : i.items) {
      if (!item->weak.expired()) {
        (std::get<1>(key) == typeid(Bytes) ? stats.rawBytes : stats.decodedBytes) += item->size;
      }
    }
    return stats;
  }

  ResourceState
  ResourceManager::state(std::string uri, std::type_index type, std::string options) const {
    uri = normalize(uri);
    {
      std::lock_guard lock(impl_->queueMutex);
      if (impl_->queued.contains({uri, type, options})) {
        return ResourceState::Queued;
      }
    }
    auto stream = vfs.openStream(uri);
    if (!stream) {
      return ResourceState::Unloaded;
    }
    auto& i = *impl_;
    std::lock_guard lock(i.mutex);
    auto it = i.items.find({uri, type, options, stream->metadata().revision});
    if (it == i.items.end()) {
      return ResourceState::Unloaded;
    }
    auto& item = *it->second;
    return item.state == ResourceState::Ready && item.weak.expired() ? ResourceState::Unloaded
                                                                     : item.state;
  }

  void ResourceManager::extractionRoot(std::string prefix, fs::path directory, bool temporary) {
    std::lock_guard lock(impl_->mounts);
    check(prefixOf(prefix).ends_with("://"), "Expected extraction scheme root");
    fs::create_directories(directory);
    impl_->roots.insert_or_assign(prefixOf(prefix),
      Root{DirectoryMount(directory, true), temporary});
  }

  ResourceHandle<fs::path> ResourceManager::materialize(std::string uri) {
    uri = normalize(uri);
    auto& i = *impl_;
    auto data = read(uri);
    std::lock_guard lock(i.mounts);
    auto target = i.policy(uri).extractTo;
    auto scheme = target.substr(0, target.find("://") + 3);
    check(i.roots.contains(scheme), "Missing extraction root: " + scheme);
    auto& root = i.roots.at(scheme);
    auto key = target.substr(scheme.size()) + uri.substr(0, uri.find(':')) + "/"
      + std::to_string(checksum(*data)) + "-" + std::to_string(data->size()) + "/"
      + uri.substr(uri.find("://") + 3);
    auto& dir = root.directory;
    auto path = dir.physical(key);
    auto& state = i.leases[path];
    if (!state) {
      state = std::make_shared<LeaseState>();
    }
    std::lock_guard fileLock(state->mutex);
    auto existing = dir.open(key);
    if (!existing || existing->metadata().size != data->size() || existing->read() != *data) {
      dir.write(key, *data);
      auto written = dir.open(key);
      check(written && written->read() == *data, "Extraction verification failed");
    }
    auto lease = i.extracted[path].lock();
    if (!lease) {
      lease = std::make_shared<Materialized>();
      lease->path = path;
      lease->state = state;
      lease->generation = ++state->generation;
      if (root.temporary) {
        lease->cleanup = std::make_shared<DirectoryMount>(dir);
        lease->key = key;
      }
      i.extracted[path] = lease;
    }
    return {lease, &lease->path};
  }
}  // namespace ladybyte::resources

namespace ladybyte::resources {
  bool Bundle::useLooseFiles(const std::filesystem::path& output) {
    auto path = output / ".lbpack/loose.index";
    if (!std::filesystem::exists(path)) {
      return false;
    }
    std::ifstream input(path);
    check(bool(input), "Cannot open loose resource index");
    std::map<std::string, std::shared_ptr<LoosePackage>> sources;
    std::string name, key, root, file;
    while (input >> std::ws && !input.eof()) {
      check(bool(input >> std::quoted(name) >> std::quoted(key) >> std::quoted(root)
              >> std::quoted(file)),
        "Malformed loose resource index");
      check(catalog.packages.at(name).entries.contains(key), "Stale loose resource index");
      auto& source = sources[name];
      if (!source) {
        source = std::make_shared<LoosePackage>();
      }
      source->add(key, root, file);
    }
    loose.clear();
    loose.insert(sources.begin(), sources.end());
    return true;
  }
}  // namespace ladybyte::resources
