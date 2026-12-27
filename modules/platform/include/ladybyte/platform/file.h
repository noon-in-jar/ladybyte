#pragma once

#include <ladybyte/core/result.h>
#include <ladybyte/platform/error.h>
#include <ladybyte/platform/export.h>

#include <chrono>
#include <cstddef>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ladybyte::platform::files {
  enum class Directory {
    Application,  ///< Directory containing the running application.
    ApplicationStorage,  ///< Persistent app-specific data.
    User,
    Documents,
    Desktop,
    Downloads,
    Cache,
    Temporary,
  };

  struct Info {
      bool directory{};
      uintmax_t size{};  ///< Zero for directories and when the size is unavailable.
      std::filesystem::file_time_type modified{};
  };

  /// A filesystem path with the access policy of its originating directory.
  /// Child paths cannot be absolute or contain parent traversal components.
  class LB_PLATFORM_API File {
      std::filesystem::path path_;
      std::filesystem::path root_;
      bool writable_{};

      File(std::filesystem::path path, std::filesystem::path root, bool writable)
        : path_(std::move(path)), root_(std::move(root)), writable_(writable) {}

      core::Result<void, Error> ensureContained() const;

    public:
      /// Resolve a native standard directory. ApplicationStorage and Cache
      /// require a nonempty application identifier. Temporary is system-owned.
      static core::Result<File, Error> directory(Directory kind, std::string_view applicationId = {});

      /// Resolve installed application assets returned by the existing asset resolver.
      /// This location is always read-only through this API.
      static core::Result<File, Error> applicationDirectory(std::filesystem::path root);

      const std::filesystem::path& path() const noexcept {
        return path_;
      }

      bool writable() const noexcept {
        return writable_;
      }

      core::Result<File, Error> child(std::filesystem::path relative) const;
      core::Result<bool, Error> exists() const;
      core::Result<Info, Error> info() const;
      core::Result<std::vector<File>, Error> list() const;
      core::Result<void, Error> createDirectories() const;
      core::Result<std::vector<std::byte>, Error> readBytes() const;
      core::Result<std::string, Error> readText() const;
      core::Result<void, Error> writeBytes(std::span<const std::byte> bytes) const;
      core::Result<void, Error> writeText(std::string_view text) const;
      core::Result<void, Error> copyTo(const File& destination, bool overwrite = false) const;
      core::Result<void, Error> moveTo(const File& destination, bool overwrite = false) const;
      core::Result<void, Error> remove() const;
  };

  inline core::Result<File, Error> applicationDirectory() {
    return File::directory(Directory::Application);
  }
  inline core::Result<File, Error> applicationDirectory(std::filesystem::path resourceRoot) {
    return File::applicationDirectory(std::move(resourceRoot));
  }
  inline core::Result<File, Error> applicationStorageDirectory(std::string_view applicationId) {
    return File::directory(Directory::ApplicationStorage, applicationId);
  }
  inline core::Result<File, Error> userDirectory() {
    return File::directory(Directory::User);
  }
  inline core::Result<File, Error> documentsDirectory() {
    return File::directory(Directory::Documents);
  }
  inline core::Result<File, Error> desktopDirectory() {
    return File::directory(Directory::Desktop);
  }
  inline core::Result<File, Error> downloadsDirectory() {
    return File::directory(Directory::Downloads);
  }
  inline core::Result<File, Error> cacheDirectory(std::string_view applicationId) {
    return File::directory(Directory::Cache, applicationId);
  }
  inline core::Result<File, Error> temporaryDirectory() {
    return File::directory(Directory::Temporary);
  }
}  // namespace ladybyte::platform::files
