#include <ladybyte/platform/file_locations.h>

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_filesystem.h>

#include <memory>
#include <string>

namespace ladybyte::platform {
  core::Result<std::filesystem::path, Error> preferencesDirectory(
    std::string_view organization, std::string_view application) {
    if (organization.empty() || application.empty() || organization.contains('\0')
      || application.contains('\0')) {
      return std::unexpected(Error{ErrorCode::FileLocationFailed,
        "Expected nonempty organization and application names without embedded NULs"});
    }

    const std::string org(organization);
    const std::string app(application);
    std::unique_ptr<char, decltype(&SDL_free)> path(
      SDL_GetPrefPath(org.c_str(), app.c_str()), SDL_free);
    if (!path) {
      return std::unexpected(Error{ErrorCode::FileLocationFailed, SDL_GetError()});
    }
    return std::filesystem::path(path.get());
  }
}  // namespace ladybyte::platform
