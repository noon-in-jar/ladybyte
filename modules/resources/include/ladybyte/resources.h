#pragma once
#include <ladybyte/resources/export.h>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <mutex>
#include <span>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <typeindex>
#include <vector>

namespace ladybyte::resources {
  using Bytes = std::vector<std::byte>;
  using View = std::span<const std::byte>;
  template <class T>
  using ResourceHandle = std::shared_ptr<const T>;
  using MountHandle = uint64_t;

  /// Invalid paths, unsupported policies and I/O or decoding failures.
  struct ResourceError : std::runtime_error {
      using runtime_error::runtime_error;
  };

  /// Canonical URI or relative provider key. Rejects traversal above the root.
  LB_RESOURCES_API std::string normalize(std::string path);
  /// Resolve a reference relative to the containing file.
  LB_RESOURCES_API std::string resolve(std::string origin, std::string reference);

  /// Logical byte length and provider revision for invalidation.
  struct ResourceMetadata {
      uint64_t size{}, revision{};
  };

  /// Immutable seekable source. readAt uses independent caller-owned offsets.
  class LB_RESOURCES_API ResourceStream {
    public:
      virtual ~ResourceStream() = default;
      virtual ResourceMetadata metadata() const = 0;
      virtual size_t readAt(uint64_t offset, std::span<std::byte> destination) const = 0;

      /// Borrow contiguous storage until stream release, or empty for copying fallback.
      virtual View mapped() const {
        return {};
      }

      Bytes read(uint64_t limit = 512ull << 20) const;
  };

  using Stream = ResourceHandle<ResourceStream>;
  /// Retain an immutable byte vector without copying.
  LB_RESOURCES_API Stream memory(ResourceHandle<Bytes> bytes);
  /// Borrow compiled arrays. The input must have static storage duration.
  LB_RESOURCES_API Stream staticMemory(View bytes);

  /// Provider operations take canonical relative keys. Missing files return null.
  class LB_RESOURCES_API Mount {
    public:
      virtual ~Mount() = default;
      virtual Stream open(std::string key) const = 0;
      virtual std::vector<std::string> files() const = 0;
      virtual void write(std::string key, View bytes);
  };

  class LB_RESOURCES_API MemoryMount final : public Mount {
      std::map<std::string, Stream> data_;
      mutable std::mutex mutex_;

    public:
      Stream open(std::string key) const override;
      std::vector<std::string> files() const override;
      void write(std::string key, View bytes) override;
  };

  /// Root must exist. Writes replace files atomically.
  class LB_RESOURCES_API DirectoryMount final : public Mount {
      std::filesystem::path root_;
      bool writable_;

    public:
      explicit DirectoryMount(std::filesystem::path root, bool writable = false);
      Stream open(std::string key) const override;
      std::vector<std::string> files() const override;
      void write(std::string key, View bytes) override;
      /// Remove a managed file without following links.
      void remove(std::string key);
      std::filesystem::path physical(std::string key) const;
  };

  /// A package-shaped view of configured development files only.
  class LB_RESOURCES_API LoosePackage final : public Mount {
      std::map<std::string, std::pair<DirectoryMount, std::string>> files_;

    public:
      void add(std::string key, std::filesystem::path root, std::string file);
      Stream open(std::string key) const override;
      std::vector<std::string> files() const override;
  };

  /// Read-only indexed LBP archive. Open streams retain their backing store.
  class LB_RESOURCES_API PackageMount final : public Mount {
      std::map<std::string, Stream> data_;
      void parse(Stream source);

    public:
      explicit PackageMount(const std::filesystem::path& path);
      explicit PackageMount(ResourceHandle<Bytes> bytes);
      explicit PackageMount(Stream source);
      Stream open(std::string key) const override;
      std::vector<std::string> files() const override;
  };

  /// Descending priority, newest first on ties. Operations snapshot the mount table.
  class LB_RESOURCES_API VirtualFileSystem {
      struct Entry {
          std::string prefix;
          int priority;
          MountHandle id;
          std::shared_ptr<Mount> provider;
      };

      std::vector<Entry> entries_;
      mutable std::mutex mutex_;
      MountHandle next_{};
      std::vector<Entry> snapshot() const;

    public:
      /// Register a provider at a scheme root or subdirectory.
      MountHandle mount(std::string prefix, std::shared_ptr<Mount> provider, int priority = 0);
      /// Construct a provider once on first matching I/O. Failed factories may be retried.
      MountHandle mountLazy(std::string prefix,
        std::function<std::shared_ptr<Mount>()> factory,
        int priority = 0);
      /// Remove a provider from future snapshots.
      void unmount(MountHandle id);
      Stream openStream(std::string uri) const;
      bool exists(std::string uri) const;
      ResourceMetadata metadata(std::string uri) const;
      Bytes read(std::string uri) const;
      std::string readText(std::string uri) const;
      /// Sorted recursive listing of visible URIs.
      std::vector<std::string> files(std::string prefix) const;
      void write(std::string uri, View data);
  };

  enum class Compression : uint8_t {
    None,
    Zstd
  };
  /// Encode a single bounded chunk using the selected codec.
  LB_RESOURCES_API Bytes compress(View input, Compression method, int level = 3);
  /// Decode one frame. Reject trailing bytes and lengths exceeding 16 MiB.
  LB_RESOURCES_API Bytes decompress(View input, Compression method, uint64_t size);

  /// Independent frames, bounded to 16 MiB per chunk.
  struct PackageEntry {
      Stream source;
      Compression compression = Compression::Zstd;
      int level = 3;
      uint32_t chunkSize = 1 << 20;
  };

  /// Serialize sorted canonical keys to a deterministic LBP v1 archive.
  LB_RESOURCES_API Bytes pack(const std::map<std::string, PackageEntry>& entries);
  /// Non-cryptographic CRC-32 for data integrity.
  LB_RESOURCES_API uint32_t checksum(View data);

  /// Effective resource settings after build-time rule resolution.
  struct Policy {
      std::string load = "on_demand", unpack = "memory", cache = "weak", extractTo = "cache://";
      uint64_t budget = UINT64_MAX;
  };

  /// Named catalog entry. Resource keys are relative to mount.
  struct Package {
      uint32_t version = 1;
      std::string file, mount = "app://", policy = "on_demand";
      int priority{};
      bool optional{}, embedded{};
      std::vector<std::string> dependencies;
      std::map<std::string, Policy> entries;
      uint64_t budget = UINT64_MAX;
  };

  /// Packages to mount and additional URIs to pin together.
  struct ResourceGroup {
      std::vector<std::string> packages, preload;
  };

  /// Versioned ownership manifest. No package I/O during parsing.
  struct LB_RESOURCES_API PackageCatalog {
      std::map<std::string, Package> packages;
      std::map<std::string, ResourceGroup> groups;
      std::string serialize() const;
      static PackageCatalog parse(std::string_view text);
      void validate() const;
  };

  /// Catalog and retained streams for embedded packages keyed by name.
  struct LB_RESOURCES_API Bundle {
      PackageCatalog catalog;
      std::map<std::string, Stream> embedded;
      /// Optional development providers, selected under the same package policies.
      std::map<std::string, std::shared_ptr<Mount>> loose;
      /// Optional external archives supplied by a platform resource adapter.
      std::map<std::string, Stream> external;
      /// Use the trusted lbpack development index if present beside build outputs.
      bool useLooseFiles(const std::filesystem::path& output);
  };
  /// State of a specific URI, type and loader option combination.
  enum class ResourceState {
    Unloaded,
    Queued,
    Loading,
    Ready,
    Failed
  };

  /// Live tracked data and cumulative request counters.
  struct CacheStats {
      uint64_t rawBytes{}, decodedBytes{}, hits{}, misses{};
  };
  class ResourceManager;

  /// Borrowed during decoding. Load dependencies synchronously with load().
  struct ResourceLoadContext {
      ResourceManager& manager;
      std::string uri, options;
      Stream stream;
      Policy policy;
      template <class T>
      ResourceHandle<T> load(std::string reference, std::string options = {}) const;
  };
  template <class T>
  using ResourceLoader = std::function<ResourceHandle<T>(const ResourceLoadContext&)>;
  using Progress = std::function<void(size_t, size_t)>;

  /// Configure mounts, loaders and catalog before dispatching client work.
  class LB_RESOURCES_API ResourceManager {
      using Value = ResourceHandle<void>;
      using Decoder = std::function<Value(const ResourceLoadContext&)>;
      struct Impl;
      std::unique_ptr<Impl> impl_;
      Value fetch(std::type_index, std::string, std::string);
      void registerDecoder(std::type_index, Decoder, std::function<size_t(Value)>);
      void enqueue(std::string uri,
        std::type_index type,
        std::string options,
        std::function<void()> job);

    public:
      VirtualFileSystem vfs;
      explicit ResourceManager(size_t concurrency = 2);
      ~ResourceManager();
      /// Inspect effective entry settings without mounting or reading data.
      Policy policy(std::string uri) const;
      /// Base is an absolute directory for external archives.
      void initialize(Bundle bundle, std::filesystem::path base);
      void initialize(const std::filesystem::path& catalog);
      /// Explicitly mount this package and its dependencies.
      void mountPackage(std::string name);
      /// Release explicit ownership while retaining active group dependencies.
      void unmountPackage(std::string name);
      bool mounted(std::string name) const;
      /// Acquire all named packages and owners of group preload entries.
      void mountGroup(std::string name);
      void unmountGroup(std::string name);
      ResourceGroup group(std::string name) const;
      /// Pin raw non-streaming, non-manual entries, reporting completed file counts.
      void preloadPackage(std::string name, Progress progress = {}, std::stop_token stop = {});
      /// Mount the group and pin its preload list plus package preload entries.
      void preloadGroup(std::string name, Progress progress = {}, std::stop_token stop = {});
      /// Resolve and lazily mount the owner. Throws on absence.
      Stream openStream(std::string uri);
      ResourceHandle<Bytes> read(std::string uri);
      std::string readText(std::string uri);
      /// Register a writable extraction root, e.g. cache://.
      void extractionRoot(std::string prefix,
        std::filesystem::path directory,
        bool removeOnRelease = false);
      /// Keep this lease alive until native consumers close the file.
      ResourceHandle<std::filesystem::path> materialize(std::string uri);

      /// Register once per type. The decoder and size callback may run concurrently.
      template <class T>
      void registerLoader(
        ResourceLoader<T> decode,
        std::function<size_t(const T&)> measure = [](const T&) {
          return sizeof(T);
        }) {
        registerDecoder(typeid(T), std::move(decode), [measure](Value v) {
          return measure(*static_cast<const T*>(v.get()));
        });
      }

      /// Decode synchronously or join an existing load of the same revision.
      template <class T>
      ResourceHandle<T> load(std::string uri, std::string options = {}) {
        return std::static_pointer_cast<const T>(
          fetch(typeid(T), std::move(uri), std::move(options)));
      }

      /// Cancellation is per subscriber. Shared work may finish for other callers.
      template <class T>
      std::future<ResourceHandle<T>> loadAsync(std::string uri,
        std::string options = {},
        std::stop_token stop = {},
        Progress progress = {}) {
        uri = normalize(uri);
        auto task = std::make_shared<std::packaged_task<ResourceHandle<T>()>>(
          [this, uri, options, stop, progress] {
            if (stop.stop_requested()) {
              throw ResourceError("Cancelled");
            }
            if (progress) {
              progress(0, 1);
            }
            auto result = load<T>(uri, options);
            if (stop.stop_requested()) {
              throw ResourceError("Cancelled");
            }
            if (progress) {
              progress(1, 1);
            }
            return result;
          });
        auto future = task->get_future();
        enqueue(uri, typeid(T), options, [task] {
          (*task)();
        });
        return future;
      }

      /// Poll previously loaded URIs and invalidate dependent resources. Return changed roots.
      std::vector<std::string> pollChanges();
      /// Discard cached revisions and all dependent decodes. Live handles survive.
      void invalidate(std::string uri);
      void evictPackage(std::string name);
      /// Evict least recently used, unreferenced LRU values to the requested byte limit.
      void trim(uint64_t budget = 0);
      /// Configure the global soft LRU byte limit.
      void setBudget(uint64_t bytes);
      /// Configure a soft byte limit for one decoded type or Bytes.
      void setTypeBudget(std::type_index type, uint64_t bytes);
      CacheStats statistics() const;
      ResourceState
      state(std::string uri, std::type_index type = typeid(Bytes), std::string options = {}) const;
  };

  template <class T>
  ResourceHandle<T> ResourceLoadContext::load(std::string reference, std::string opts) const {
    return manager.load<T>(resolve(uri, reference), opts);
  }

  /// Defined by the generated resources.cpp.
  Bundle embeddedResources();
}  // namespace ladybyte::resources
