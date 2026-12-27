# File access

API reference: [File](api:platform::files::File).

`ladybyte::platform::files::File` from `<ladybyte/platform.h>` wraps a native
path with an explicit read/write policy. Use `File::directory()` for standard
locations and `child()` for a relative path below one of those locations.

```cpp
using namespace ladybyte::platform::files;

auto cache = cacheDirectory("com.example.game");
if (!cache) throw std::runtime_error(cache.error().message);
auto save = cache->child("settings.json");
if (!save) throw std::runtime_error(save.error().message);
if (auto result = save->writeText("{}\n"); !result) {
  throw std::runtime_error(result.error().message);
}
```

Supported standard locations are the application executable directory,
application storage, user home, Documents, Desktop, Downloads, Cache, and
Temporary. Application storage and cache require an application identifier.
Directory lookup returns the system-selected path; it does not create user
folders. Call `createDirectories()` when the application needs to create a
directory. Temporary paths may be removed by the operating system.

Windows uses Known Folders for user locations. macOS uses Foundation directory
URLs. Linux uses `$XDG_DATA_HOME/ladybyte/<app-id>` for persistent application
storage and `$XDG_CACHE_HOME/ladybyte/<app-id>` for cache, with the XDG defaults
when those variables are unset or invalid. Linux Documents, Desktop and
Downloads use `user-dirs.dirs` settings before falling back to names under the
home directory. Windows and macOS application storage use SDL's native
per-application preference location. All paths are native
`std::filesystem::path` values, so their encoding follows the host filesystem
API.

`applicationDirectory(path)` wraps the installed asset root supplied by
`assets::applicationResourceDirectory()` as read-only. Asset loading and
virtual resources should continue to use the resources module; this API does
not replace `VirtualFileSystem` or resource streams.

`child()` rejects absolute paths and any `..` component. Read/write methods
operate on files, while `list()` enumerates one directory level. Copy and move
operate on files. `writeBytes()` truncates the destination. `remove()` removes
one file or an empty directory. Writes, directory creation, moves and removal
fail with `FileAccessDenied` when the `File` came from the read-only
application directory. Before I/O, the API resolves existing symlinks and
rejects paths that escape the originating directory. This check is not an
OS-level sandbox against another process changing symlinks concurrently.
`FileNotFound`, `FileAccessDenied`,
`UnsupportedOperation`, `InvalidFilePath`, and `FileOperationFailed` identify
common error classes; the message includes the native error where available.

Android supports private application storage, app cache, temporary storage and
the app-private user directory. The packaged application assets are not
exposed as a native path; continue to use the assets/resource APIs. General
Documents, Desktop and Downloads access requires a user-authorized document
provider and is not included yet. Unsupported directory requests return
`UnsupportedOperation` rather than a desktop HOME/XDG path.

iOS supports the bundle resource directory, sandboxed application storage,
cache, temporary storage, the sandbox home and Documents. Desktop and Downloads
are unsupported because iOS has no general user-visible locations; a native
document picker is a separate capability that is not included yet.
The shared file implementation is installed as source with the UIKit SDK;
the SDL platform target on iOS selects the same Foundation sandbox adapter.
Android cross-compiles the shared implementation and its SDL3 Android
resolver from the installed Android source payload. No host binary is reused.

Desktop Windows, macOS and Linux support all listed directories. Web browser
storage and user-authorized file selection are not implemented by this API.
No unrestricted native filesystem access is exposed to Web applications.

## References

- [XDG Base Directory Specification](https://specifications.freedesktop.org/basedir/latest/)
- [Windows Known Folders](https://learn.microsoft.com/en-us/windows/win32/shell/known-folders)
- [Apple standard directories](https://developer.apple.com/documentation/foundation/url/documentsdirectory)
