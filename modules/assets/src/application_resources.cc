#include <ladybyte/assets/application_resources.h>

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_filesystem.h>
#ifdef __ANDROID__
  #include <SDL3/SDL_iostream.h>
  #include <SDL3/SDL_system.h>
#endif

#include <algorithm>
#include <memory>
#include <mutex>
#include <utility>

namespace ladybyte::assets {
#ifdef __ANDROID__
  namespace {
    // SDL can open relative paths inside the APK. Serialize seeks on the
    // retained stream; ResourceStream offsets remain independent for callers.
    class ApkStream final : public resources::ResourceStream {
        std::unique_ptr<SDL_IOStream, decltype(&SDL_CloseIO)> io_;
        uint64_t size_;
        mutable std::mutex mutex_;

      public:
        explicit ApkStream(std::unique_ptr<SDL_IOStream, decltype(&SDL_CloseIO)> io)
          : io_(std::move(io)) {
          auto size = SDL_GetIOSize(io_.get());
          if (size < 0) {
            throw resources::ResourceError(SDL_GetError());
          }
          size_ = static_cast<uint64_t>(size);
        }

        resources::ResourceMetadata metadata() const override {
          return {size_, 0};
        }

        size_t readAt(uint64_t offset, std::span<std::byte> destination) const override {
          if (offset >= size_ || destination.empty()) {
            return 0;
          }
          std::lock_guard lock(mutex_);
          auto length = static_cast<size_t>(std::min<uint64_t>(size_ - offset, destination.size()));
          if (SDL_SeekIO(io_.get(), static_cast<Sint64>(offset), SDL_IO_SEEK_SET) < 0) {
            throw resources::ResourceError(SDL_GetError());
          }
          auto count = SDL_ReadIO(io_.get(), destination.data(), length);
          if (count != length) {
            throw resources::ResourceError("Short APK resource read");
          }
          return count;
        }
    };
  }  // namespace
#endif

  std::filesystem::path applicationResourceDirectory(resources::Bundle& bundle) {
#ifdef __ANDROID__
    auto base = SDL_GetAndroidInternalStoragePath();
    if (!base) {
      throw resources::ResourceError(SDL_GetError());
    }
    bundle.catalog.validate();
    for (const auto& [name, package] : bundle.catalog.packages) {
      if (package.embedded || (package.optional && package.entries.empty())) {
        continue;
      }
      auto path = "resources/" + package.file;
      auto* io = SDL_IOFromFile(path.c_str(), "rb");
      if (!io) {
        throw resources::ResourceError("Missing APK resource: " + path + ": " + SDL_GetError());
      }
      // Take ownership immediately, including when allocating the shared stream fails.
      std::unique_ptr<SDL_IOStream, decltype(&SDL_CloseIO)> handle(io, SDL_CloseIO);
      bundle.external[name] = std::make_shared<ApkStream>(std::move(handle));
    }
    return base;
#else
    (void)bundle;
    auto base = SDL_GetBasePath();
    if (!base) {
      throw resources::ResourceError(SDL_GetError());
    }
    return std::filesystem::path(base) / "resources";
#endif
  }
}  // namespace ladybyte::assets
