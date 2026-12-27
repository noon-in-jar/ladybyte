#include "../../files/file_backend.h"

#include <cstdlib>
#include <fstream>
#include <memory>
#include <string>
#include <utility>

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_filesystem.h>
#ifdef __ANDROID__
#include <SDL3/SDL_system.h>
#endif

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <shlobj.h>
#endif

namespace ladybyte::platform::files::detail {
  namespace fs = std::filesystem;

  namespace {
    auto error(std::string message) {
      return core::Result<fs::path, Error>(std::unexpected(
        Error{ErrorCode::FileOperationFailed, std::move(message)}));
    }

#ifdef _WIN32
    core::Result<fs::path, Error> knownFolder(REFKNOWNFOLDERID id) {
      const auto initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
      const bool ownsCom = initialized == S_OK || initialized == S_FALSE;
      if (FAILED(initialized) && initialized != RPC_E_CHANGED_MODE) {
        return std::unexpected(Error{ErrorCode::FileOperationFailed,
          "Could not initialize COM for Windows known-folder lookup"});
      }
      PWSTR raw = nullptr;
      const auto status = SHGetKnownFolderPath(id, KF_FLAG_DEFAULT, nullptr, &raw);
      if (ownsCom) CoUninitialize();
      if (FAILED(status)) {
        if (raw) CoTaskMemFree(raw);
        return std::unexpected(Error{ErrorCode::FileOperationFailed,
          "Windows could not resolve the requested known folder (HRESULT "
            + std::to_string(static_cast<unsigned long>(status)) + ")"});
      }
      if (!raw) {
        return std::unexpected(Error{ErrorCode::FileOperationFailed,
          "Windows returned an empty known-folder path"});
      }
      fs::path result(raw);
      CoTaskMemFree(raw);
      return result;
    }
#elif !defined(__ANDROID__)
    std::string env(const char* name) {
      const char* value = std::getenv(name);
      return value ? value : "";
    }

    fs::path homeDirectory() {
      const auto home = env("HOME");
      return home.empty() ? fs::path{} : fs::path(home);
    }

    fs::path xdgHome(const char* name, const char* fallback) {
      const auto value = env(name);
      if (!value.empty() && fs::path(value).is_absolute()) return value;
      return homeDirectory() / fallback;
    }

    std::string userDirectorySetting(std::string_view key) {
      const auto config = xdgHome("XDG_CONFIG_HOME", ".config") / "user-dirs.dirs";
      std::ifstream input(config);
      std::string line;
      while (std::getline(input, line)) {
        if (!line.starts_with(key) || line.size() <= key.size() || line[key.size()] != '=') continue;
        auto value = line.substr(key.size() + 1);
        if (value.size() < 2 || value.front() != '"' || value.back() != '"') return {};
        value = value.substr(1, value.size() - 2);
        std::string expanded;
        for (size_t i = 0; i < value.size(); ++i) {
          if (value[i] == '\\' && i + 1 < value.size()) {
            expanded.push_back(value[++i]);
          } else if (value.compare(i, 5, "$HOME") == 0) {
            expanded += env("HOME");
            i += 4;
          } else if (value[i] == '$') {
            return {};
          } else {
            expanded.push_back(value[i]);
          }
        }
        if (fs::path(expanded).is_absolute()) return expanded;
        return {};
      }
      return {};
    }
#endif
  }  // namespace

  core::Result<fs::path, Error> nativeDirectory(Directory kind, std::string_view applicationId) {
    if (kind == Directory::Application) {
#ifdef __ANDROID__
      return std::unexpected(Error{ErrorCode::UnsupportedOperation,
        "Android application assets are package resources, not a native filesystem directory"});
#else
      const char* path = SDL_GetBasePath();
      if (!path) return error(SDL_GetError());
      return fs::path(path);
#endif
    }
    if (kind == Directory::ApplicationStorage) {
#if !defined(_WIN32) && !defined(__APPLE__) && !defined(__ANDROID__)
      const auto home = homeDirectory();
      if (home.empty()) return error("HOME is not set; cannot resolve application storage");
      return xdgHome("XDG_DATA_HOME", ".local/share") / "ladybyte" / std::string(applicationId);
#else
      const std::string id(applicationId);
      std::unique_ptr<char, decltype(&SDL_free)> path(SDL_GetPrefPath("Ladybyte", id.c_str()), SDL_free);
      if (!path) return error(SDL_GetError());
      return fs::path(path.get());
#endif
    }
#ifdef __ANDROID__
    if (kind == Directory::User) {
      const char* path = SDL_GetAndroidInternalStoragePath();
      if (!path) return error(SDL_GetError());
      return fs::path(path);
    }
    if (kind == Directory::Cache || kind == Directory::Temporary) {
      const char* path = SDL_GetAndroidCachePath();
      if (!path) return error(SDL_GetError());
      return fs::path(path);
    }
    // Never fall through to HOME/XDG directories on Android. Shared public
    // storage and document providers require a separate user-authorized API.
    return std::unexpected(Error{ErrorCode::UnsupportedOperation,
      "The requested directory is not available in the Android app sandbox; use a document picker"});
#elif defined(_WIN32)
    switch (kind) {
      case Directory::User: return knownFolder(FOLDERID_Profile);
      case Directory::Documents: return knownFolder(FOLDERID_Documents);
      case Directory::Desktop: return knownFolder(FOLDERID_Desktop);
      case Directory::Downloads: return knownFolder(FOLDERID_Downloads);
      case Directory::Cache: {
        auto base = knownFolder(FOLDERID_LocalAppData);
        if (!base) return base;
        return *base / "Ladybyte" / std::string(applicationId);
      }
      default: break;
    }
#else
    const auto home = homeDirectory();
    if (home.empty() && kind != Directory::Temporary) {
      return error("HOME is not set; cannot resolve user directory");
    }
    switch (kind) {
      case Directory::User: return home;
      case Directory::Documents:
        if (auto path = userDirectorySetting("XDG_DOCUMENTS_DIR"); !path.empty()) return path;
        return home / "Documents";
      case Directory::Desktop:
        if (auto path = userDirectorySetting("XDG_DESKTOP_DIR"); !path.empty()) return path;
        return home / "Desktop";
      case Directory::Downloads:
        if (auto path = userDirectorySetting("XDG_DOWNLOAD_DIR"); !path.empty()) return path;
        return home / "Downloads";
      case Directory::Cache: {
        const auto base = env("XDG_CACHE_HOME");
        return (base.empty() || !fs::path(base).is_absolute() ? home / ".cache" : fs::path(base))
          / "ladybyte" / std::string(applicationId);
      }
      default: break;
    }
#endif
    return std::unexpected(Error{ErrorCode::UnsupportedOperation,
      "The requested standard directory is not available on this platform"});
  }
}  // namespace ladybyte::platform::files::detail
