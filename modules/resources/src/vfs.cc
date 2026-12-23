#include <algorithm>
#include <fstream>
#include <random>
#include <set>
#include <sstream>
#include <utility>

#include "internal.h"
#ifndef _WIN32
  #include <fcntl.h>
  #include <sys/mman.h>
  #include <sys/stat.h>
  #include <unistd.h>
#else
  #define NOMINMAX
  #include <windows.h>
#endif

namespace ladybyte::resources {
  namespace fs = std::filesystem;

  std::string normalize(std::string path) {
    std::string root;
    auto pos = path.find("://");
    if (pos != path.npos) {
      auto scheme = path.substr(0, pos);
      check(!scheme.empty() && scheme.size() <= 255
          && scheme.find_first_not_of(
               "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789+-.")
            == scheme.npos
          && std::isalpha((unsigned char)scheme.front()),
        "Invalid scheme");
      for (auto& c : scheme) {
        c = std::tolower((unsigned char)c);
      }
      root = scheme + "://";
      path.erase(0, pos + 3);
    }
    check(!path.starts_with('/') && path.find_first_of("\\:*?\"<>|#%") == path.npos
        && path.size() <= 4096,
      "Invalid path: " + path);
    for (unsigned char c : path) {
      check(c >= 32 && c != 127, "Control character in path");
    }
    std::istringstream input(path);
    std::vector<std::string> parts;
    for (std::string part; std::getline(input, part, '/');) {
      if (part.empty() || part == ".") {
        continue;
      }
      if (part == "..") {
        check(!parts.empty(), "Resource traversal");
        parts.pop_back();
        continue;
      }
      check(!part.ends_with('.') && !part.ends_with(' ') && part.size() <= 255,
        "Invalid component: " + part);
      auto device = part.substr(0, part.find('.'));
      for (auto& c : device) {
        c = std::toupper((unsigned char)c);
      }
      check(device != "CON" && device != "NUL" && device != "PRN" && device != "AUX"
          && !(device.size() == 4 && (device.starts_with("COM") || device.starts_with("LPT"))
            && std::isdigit((unsigned char)device.back())),
        "Reserved path");
      parts.push_back(part);
    }
    for (auto& part : parts) {
      if (!root.empty() && !root.ends_with('/')) {
        root += '/';
      }
      root += part;
    }
    return root;
  }

  std::string resolve(std::string origin, std::string reference) {
    if (reference.contains("://")) {
      return normalize(reference);
    }
    check(!reference.empty() && !reference.starts_with('/'), "Invalid reference");
    origin = normalize(origin);
    return normalize(origin.substr(0, origin.rfind('/') + 1) + reference);
  }

  Bytes ResourceStream::read(uint64_t limit) const {
    auto n = metadata().size;
    check(n <= limit && n <= SIZE_MAX, "Resource too large for full read");
    Bytes data(n);
    check(readAt(0, data) == n, "Short read");
    return data;
  }

  void Mount::write(std::string, View) {
    throw ResourceError("Read-only mount");
  }

  namespace {
    struct Buffer final : ResourceStream {
        ResourceHandle<Bytes> owner;
        View data;
        uint64_t revision{};

        ResourceMetadata metadata() const override {
          return {data.size(), revision};
        }

        View mapped() const override {
          return data;
        }

        size_t readAt(uint64_t offset, std::span<std::byte> dst) const override {
          auto src = mapped();
          if (offset >= src.size()) {
            return 0;
          }
          auto n = std::min(dst.size(), src.size() - size_t(offset));
          std::copy_n(src.begin() + offset, n, dst.begin());
          return n;
        }
    };
#ifndef _WIN32
    struct Descriptor {
        int fd;

        explicit Descriptor(int value)
          : fd(value) {
        }

        Descriptor(const Descriptor&) = delete;

        ~Descriptor() {
          if (fd >= 0) {
            close(fd);
          }
        }
    };

    // Walk relative to an open directory, never following intermediate links.
    int parent(const fs::path& root, const fs::path& key, bool create) {
      Descriptor dir(::open(root.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC));
      check(dir.fd >= 0, "Cannot open root");
      for (const auto& part : key.parent_path()) {
        if (create && mkdirat(dir.fd, part.c_str(), 0700) < 0 && errno != EEXIST) {
          throw ResourceError("Cannot create directory");
        }
        int next = openat(dir.fd, part.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
        if (next < 0 && errno == ENOENT && !create) {
          return -1;
        }
        check(next >= 0, "Unsafe directory: " + part.string());
        close(dir.fd);
        dir.fd = next;
      }
      return std::exchange(dir.fd, -1);
    }

    struct File final : ResourceStream {
        Descriptor file;
        ResourceMetadata info;
        mutable std::once_flag once;
        mutable void* address = MAP_FAILED;

        explicit File(int fd)
          : file(fd) {
          struct stat st{};
          check(fstat(fd, &st) == 0 && S_ISREG(st.st_mode) && st.st_size >= 0, "Invalid file");
          info = {uint64_t(st.st_size),
            uint64_t(st.st_ino) * 1099511628211ull ^ uint64_t(st.st_mtime) ^ uint64_t(st.st_size)};
  #ifdef __APPLE__
          info.revision ^= uint64_t(st.st_mtimespec.tv_nsec) << 32;
  #elif defined(__linux__)
          info.revision ^= uint64_t(st.st_mtim.tv_nsec) << 32;
  #endif
        }

        ~File() {
          if (address != MAP_FAILED) {
            munmap(address, info.size);
          }
        }

        ResourceMetadata metadata() const override {
          return info;
        }

        View mapped() const override {
          std::call_once(once, [&] {
            if (info.size && info.size <= SIZE_MAX) {
              address = mmap(nullptr, info.size, PROT_READ, MAP_PRIVATE, file.fd, 0);
            }
          });
          if (address == MAP_FAILED) {
            return {};
          }
          return {static_cast<const std::byte*>(address), size_t(info.size)};
        }

        size_t readAt(uint64_t offset, std::span<std::byte> dst) const override {
          if (offset >= info.size) {
            return 0;
          }
          auto n = std::min<uint64_t>(dst.size(), info.size - offset);
          size_t done = 0;
          while (done < n) {
            auto count = pread(file.fd, dst.data() + done, n - done, offset + done);
            if (count < 0 && errno == EINTR) {
              continue;
            }
            check(count > 0, "File read failed");
            done += count;
          }
          return done;
        }
    };
#endif
  }  // namespace

  Stream memory(ResourceHandle<Bytes> bytes) {
    check(bool(bytes), "Missing data");
    auto stream = std::make_shared<Buffer>();
    stream->owner = bytes;
    stream->data = *bytes;
    stream->revision = checksum(*bytes);
    return stream;
  }

  Stream staticMemory(View bytes) {
    auto stream = std::make_shared<Buffer>();
    stream->data = bytes;
    stream->revision = reinterpret_cast<uintptr_t>(bytes.data());
    return stream;
  }

  Stream disk(const fs::path& path) {
#ifndef _WIN32
    return std::make_shared<File>(
      ::open(path.c_str(), O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK));
#else
    // A retained file handle supports positional access even without mapping.
    struct File final : ResourceStream {
        mutable std::mutex mutex;
        mutable std::ifstream input;
        ResourceMetadata info;

        explicit File(const fs::path& path)
          : input(path, std::ios::binary) {
          check(bool(input), "Cannot open file");
          info = {fs::file_size(path),
            uint64_t(fs::last_write_time(path).time_since_epoch().count())};
        }

        ResourceMetadata metadata() const override {
          return info;
        }

        size_t readAt(uint64_t offset, std::span<std::byte> dst) const override {
          if (offset >= info.size) {
            return 0;
          }
          std::lock_guard lock(mutex);
          size_t n = std::min<uint64_t>(dst.size(), info.size - offset);
          check(bool(input.seekg(offset).read(reinterpret_cast<char*>(dst.data()), n)),
            "Read failed");
          return n;
        }
    };

    return std::make_shared<File>(path);
#endif
  }

  Stream MemoryMount::open(std::string key) const {
    key = keyOf(key);
    std::lock_guard lock(mutex_);
    auto it = data_.find(key);
    return it == data_.end() ? nullptr : it->second;
  }

  std::vector<std::string> MemoryMount::files() const {
    std::lock_guard lock(mutex_);
    std::vector<std::string> result;
    for (auto& [key, value] : data_) {
      result.push_back(key);
    }
    return result;
  }

  void MemoryMount::write(std::string key, View bytes) {
    auto stream = memory(std::make_shared<Bytes>(bytes.begin(), bytes.end()));
    std::lock_guard lock(mutex_);
    data_[keyOf(key)] = stream;
  }

  DirectoryMount::DirectoryMount(fs::path root, bool writable)
    : root_(fs::canonical(root)),
      writable_(writable) {
    check(fs::is_directory(root_), "Expected directory");
  }

  fs::path DirectoryMount::physical(std::string key) const {
    check(fs::canonical(root_) == root_, "Root changed");
    auto path = root_;
    fs::path relative(keyOf(key));
    for (const auto& part : relative) {
      path /= part;
      check(!fs::is_symlink(path), "Symlink in resource path");
#ifdef _WIN32
      auto attrs = GetFileAttributesW(path.c_str());
      check(attrs == INVALID_FILE_ATTRIBUTES || !(attrs & FILE_ATTRIBUTE_REPARSE_POINT),
        "Reparse point");
#endif
    }
    return path;
  }

  Stream DirectoryMount::open(std::string key) const {
#ifndef _WIN32
    fs::path relative(keyOf(key));
    Descriptor dir(parent(root_, relative, false));
    if (dir.fd < 0) {
      return {};
    }
    int fd =
      openat(dir.fd, relative.filename().c_str(), O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
    if (fd < 0 && errno == ENOENT) {
      return {};
    }
    check(fd >= 0, "Cannot open " + key);
    return std::make_shared<File>(fd);
#else
    auto path = physical(key);
    return fs::exists(path) ? disk(path) : nullptr;
#endif
  }

  std::vector<std::string> DirectoryMount::files() const {
    check(fs::canonical(root_) == root_, "Root changed");
    std::vector<std::string> result;
    for (auto& item : fs::recursive_directory_iterator(root_)) {
      if (!item.is_symlink() && item.is_regular_file()) {
        auto key = item.path().lexically_relative(root_).generic_string();
        try {
          result.push_back(keyOf(key));
        } catch (const ResourceError&) {
          throw ResourceError("Invalid directory entry: " + key);
        }
      }
    }
    std::sort(result.begin(), result.end());
    return result;
  }

  void DirectoryMount::remove(std::string key) {
    check(writable_, "Read-only directory");
#ifndef _WIN32
    fs::path relative(keyOf(key));
    Descriptor dir(parent(root_, relative, false));
    if (dir.fd >= 0) {
      check(unlinkat(dir.fd, relative.filename().c_str(), 0) == 0 || errno == ENOENT,
        "Removal failed");
    }
#else
    fs::remove(physical(key));
#endif
  }

  void DirectoryMount::write(std::string key, View bytes) {
    check(writable_, "Read-only directory");
#ifndef _WIN32
    fs::path relative(keyOf(key));
    Descriptor dir(parent(root_, relative, true));
    auto tmp = ".lb-" + std::to_string(std::random_device{}());
    Descriptor out(openat(dir.fd, tmp.c_str(), O_CREAT | O_EXCL | O_WRONLY | O_CLOEXEC, 0600));
    check(out.fd >= 0, "Cannot create temporary file");
    try {
      while (!bytes.empty()) {
        auto n = ::write(out.fd, bytes.data(), bytes.size());
        if (n < 0 && errno == EINTR) {
          continue;
        }
        check(n > 0, "Write failed");
        bytes = bytes.subspan(n);
      }
      check(fsync(out.fd) == 0
          && renameat(dir.fd, tmp.c_str(), dir.fd, relative.filename().c_str()) == 0,
        "Cannot publish resource");
    } catch (...) {
      unlinkat(dir.fd, tmp.c_str(), 0);
      throw;
    }
#else
    auto path = physical(key);
    fs::create_directories(path.parent_path());
    auto temp = path;
    temp += L".lb-" + std::to_wstring(std::random_device{}());
    HANDLE file = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, 0, nullptr);
    check(file != INVALID_HANDLE_VALUE, "Temporary file failed");
    DWORD written = 0;
    bool ok = bytes.size() <= MAXDWORD
      && WriteFile(file, bytes.data(), DWORD(bytes.size()), &written, nullptr)
      && written == bytes.size();
    CloseHandle(file);
    if (!ok || !MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
      DeleteFileW(temp.c_str());
      throw ResourceError("Write failed");
    }
#endif
  }

  namespace {
    class LazyMount final : public Mount {
        mutable std::once_flag once_;
        mutable std::shared_ptr<Mount> provider_;
        std::function<std::shared_ptr<Mount>()> factory_;

        Mount& get() const {
          std::call_once(once_, [&] {
            provider_ = factory_();
            check(bool(provider_), "Empty lazy mount");
          });
          return *provider_;
        }

      public:
        explicit LazyMount(std::function<std::shared_ptr<Mount>()> factory)
          : factory_(std::move(factory)) {
        }

        Stream open(std::string key) const override {
          return get().open(key);
        }

        std::vector<std::string> files() const override {
          return get().files();
        }

        void write(std::string key, View bytes) override {
          get().write(key, bytes);
        }
    };
  }  // namespace

  MountHandle VirtualFileSystem::mountLazy(std::string prefix,
    std::function<std::shared_ptr<Mount>()> factory,
    int priority) {
    check(bool(factory), "Missing mount factory");
    return mount(prefix, std::make_shared<LazyMount>(std::move(factory)), priority);
  }

  auto VirtualFileSystem::snapshot() const -> std::vector<Entry> {
    std::lock_guard lock(mutex_);
    return entries_;
  }

  MountHandle
  VirtualFileSystem::mount(std::string prefix, std::shared_ptr<Mount> provider, int priority) {
    check(bool(provider), "Missing provider");
    prefix = prefixOf(prefix);
    std::lock_guard lock(mutex_);
    auto pos = std::find_if(entries_.begin(), entries_.end(), [&](auto& e) {
      return e.priority <= priority;
    });
    entries_.insert(pos, {prefix, priority, ++next_, provider});
    return next_;
  }

  void VirtualFileSystem::unmount(MountHandle id) {
    std::shared_ptr<Mount> retired;
    std::lock_guard lock(mutex_);
    for (auto it = entries_.begin(); it != entries_.end(); ++it) {
      if (it->id == id) {
        retired = std::move(it->provider);
        entries_.erase(it);
        return;
      }
    }
  }

  Stream VirtualFileSystem::openStream(std::string uri) const {
    uri = normalize(uri);
    for (auto& entry : snapshot()) {
      if (uri.starts_with(entry.prefix) && uri != entry.prefix) {
        if (auto source = entry.provider->open(uri.substr(entry.prefix.size()))) {
          return source;
        }
      }
    }
    return {};
  }

  bool VirtualFileSystem::exists(std::string uri) const {
    return bool(openStream(uri));
  }

  ResourceMetadata VirtualFileSystem::metadata(std::string uri) const {
    auto s = openStream(uri);
    check(bool(s), "Missing " + uri);
    return s->metadata();
  }

  Bytes VirtualFileSystem::read(std::string uri) const {
    auto s = openStream(uri);
    check(bool(s), "Missing " + uri);
    return s->read();
  }

  std::string VirtualFileSystem::readText(std::string uri) const {
    auto data = read(uri);
    return {reinterpret_cast<const char*>(data.data()), data.size()};
  }

  std::vector<std::string> VirtualFileSystem::files(std::string prefix) const {
    prefix = prefixOf(prefix);
    std::set<std::string> result;
    for (auto& e : snapshot()) {
      if (e.prefix.starts_with(prefix) || prefix.starts_with(e.prefix)) {
        for (auto& key : e.provider->files()) {
          if ((e.prefix + key).starts_with(prefix)) {
            result.insert(e.prefix + key);
          }
        }
      }
    }
    return {result.begin(), result.end()};
  }

  void VirtualFileSystem::write(std::string uri, View data) {
    uri = normalize(uri);
    for (auto& e : snapshot()) {
      if (uri.starts_with(e.prefix)) {
        e.provider->write(uri.substr(e.prefix.size()), data);
        return;
      }
    }
    throw ResourceError("No mount for " + uri);
  }
}  // namespace ladybyte::resources

namespace ladybyte::resources {
  void LoosePackage::add(std::string key, std::filesystem::path root, std::string file) {
    files_.try_emplace(std::move(key), DirectoryMount(std::move(root)), std::move(file));
  }

  Stream LoosePackage::open(std::string key) const {
    auto it = files_.find(key);
    if (it == files_.end()) {
      return {};
    }
    return it->second.first.open(it->second.second);
  }

  std::vector<std::string> LoosePackage::files() const {
    std::vector<std::string> keys;
    for (auto& [key, entry] : files_) {
      keys.push_back(key);
    }
    return keys;
  }
}  // namespace ladybyte::resources
