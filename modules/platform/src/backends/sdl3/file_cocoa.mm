#include "../../files/file_backend.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_filesystem.h>

#import <Foundation/Foundation.h>

#include <memory>
#include <string>

namespace ladybyte::platform::files::detail {
  namespace fs = std::filesystem;

  core::Result<fs::path, Error> nativeDirectory(Directory kind, std::string_view applicationId) {
    if (kind == Directory::Application) {
      const char* path = SDL_GetBasePath();
      if (!path) {
        return std::unexpected(Error{ErrorCode::FileOperationFailed, SDL_GetError()});
      }
      return fs::path(path);
    }
    if (kind == Directory::ApplicationStorage) {
      const std::string id(applicationId);
      std::unique_ptr<char, decltype(&SDL_free)> path(SDL_GetPrefPath("Ladybyte", id.c_str()), SDL_free);
      if (!path) {
        return std::unexpected(Error{ErrorCode::FileOperationFailed, SDL_GetError()});
      }
      return fs::path(path.get());
    }

    @autoreleasepool {
      if (kind == Directory::Temporary) {
        const char* path = NSFileManager.defaultManager.temporaryDirectory.fileSystemRepresentation;
        if (path) return fs::path(path);
        return std::unexpected(Error{ErrorCode::FileOperationFailed,
          "macOS could not resolve the temporary directory"});
      }
      if (kind == Directory::User) {
        const char* home = NSHomeDirectory().fileSystemRepresentation;
        if (home) return fs::path(home);
      }
      if (kind == Directory::Temporary) {
        const char* path = NSFileManager.defaultManager.temporaryDirectory.fileSystemRepresentation;
        if (path) return fs::path(path);
      }

      NSSearchPathDirectory directory;
      switch (kind) {
        case Directory::Documents: directory = NSDocumentDirectory; break;
        case Directory::Desktop: directory = NSDesktopDirectory; break;
        case Directory::Downloads: directory = NSDownloadsDirectory; break;
        case Directory::Cache: {
          NSArray<NSURL*>* urls = [NSFileManager.defaultManager
            URLsForDirectory:NSCachesDirectory inDomains:NSUserDomainMask];
          NSURL* url = urls.firstObject;
          if (url) {
            const char* path = url.fileSystemRepresentation;
            if (path) return fs::path(path) / "Ladybyte" / std::string(applicationId);
          }
          return std::unexpected(Error{ErrorCode::FileOperationFailed,
            "macOS could not resolve the user cache directory"});
        }
        default:
          return std::unexpected(Error{ErrorCode::UnsupportedOperation,
            "The requested standard directory is not available on macOS"});
      }
      NSArray<NSURL*>* urls = [NSFileManager.defaultManager
        URLsForDirectory:directory inDomains:NSUserDomainMask];
      NSURL* url = urls.firstObject;
      const char* path = url.fileSystemRepresentation;
      if (path) return fs::path(path);
      return std::unexpected(Error{ErrorCode::FileOperationFailed,
        "macOS could not resolve the requested user directory"});
    }
  }
}  // namespace ladybyte::platform::files::detail
