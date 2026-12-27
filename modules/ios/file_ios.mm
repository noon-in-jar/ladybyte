#include "../platform/src/backends/sdl3/file_backend.h"

#import <Foundation/Foundation.h>

#include <string>

namespace ladybyte::platform::files::detail {
  namespace fs = std::filesystem;

  namespace {
    std::unexpected<Error> failure(std::string message) {
      return std::unexpected(Error{ErrorCode::FileOperationFailed, std::move(message)});
    }

    core::Result<fs::path, Error> directoryPath(NSSearchPathDirectory kind) {
      NSArray<NSURL*>* urls = [NSFileManager.defaultManager
        URLsForDirectory:kind inDomains:NSUserDomainMask];
      NSURL* url = urls.firstObject;
      const char* path = url.fileSystemRepresentation;
      if (!path) return failure("iOS could not resolve the requested sandbox directory");
      return fs::path(path);
    }
  }  // namespace

  core::Result<fs::path, Error> nativeDirectory(Directory kind, std::string_view applicationId) {
    @autoreleasepool {
      if (kind == Directory::Application) {
        NSURL* url = NSBundle.mainBundle.resourceURL;
        const char* path = url.fileSystemRepresentation;
        if (path) return fs::path(path);
        return failure("iOS could not resolve the application bundle resources");
      }
      if (kind == Directory::ApplicationStorage || kind == Directory::Cache) {
        auto base = directoryPath(kind == Directory::Cache ? NSCachesDirectory : NSApplicationSupportDirectory);
        if (!base) return std::unexpected(base.error());
        return *base / "Ladybyte" / std::string(applicationId);
      }
      if (kind == Directory::User) {
        const char* path = NSHomeDirectory().fileSystemRepresentation;
        if (path) return fs::path(path);
        return failure("iOS could not resolve the app sandbox home directory");
      }
      switch (kind) {
        case Directory::Documents: return directoryPath(NSDocumentDirectory);
        case Directory::Temporary: {
          const char* path = NSTemporaryDirectory().fileSystemRepresentation;
          if (path) return fs::path(path);
          return failure("iOS could not resolve the temporary directory");
        }
        case Directory::Desktop:
        case Directory::Downloads:
          return std::unexpected(Error{ErrorCode::UnsupportedOperation,
            "iOS has no general desktop or downloads directory; use a document picker"});
        default:
          return std::unexpected(Error{ErrorCode::UnsupportedOperation,
            "The requested directory is not available on iOS"});
      }
    }
  }
}  // namespace ladybyte::platform::files::detail
