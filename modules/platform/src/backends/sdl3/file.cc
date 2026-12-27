#include <ladybyte/platform/file.h>

#include <fstream>
#include <memory>
#include <string>
#include <cerrno>
#include <system_error>

#include "file_backend.h"

namespace ladybyte::platform::files {
  namespace fs = std::filesystem;

  namespace {
    Error failure(const std::error_code& ec, std::string operation) {
      auto code = ErrorCode::FileOperationFailed;
      if (ec == std::errc::no_such_file_or_directory) {
        code = ErrorCode::FileNotFound;
      } else if (ec == std::errc::permission_denied) {
        code = ErrorCode::FileAccessDenied;
      } else if (ec == std::errc::operation_not_supported
        || ec == std::errc::not_supported) {
        code = ErrorCode::UnsupportedOperation;
      }
      return {code, std::move(operation) + ": " + ec.message()};
    }

    Error failure(std::string message) {
      return {ErrorCode::FileOperationFailed, std::move(message)};
    }

    Error openFailure(const fs::path& path, std::string operation) {
      std::error_code ec;
      const auto status = fs::status(path, ec);
      if (ec) return failure(ec, std::move(operation));
      if (!fs::exists(status)) {
        return {ErrorCode::FileNotFound, std::move(operation) + ": path does not exist"};
      }
      if (errno == EACCES || errno == EPERM) {
        return {ErrorCode::FileAccessDenied, std::move(operation) + ": permission denied"};
      }
      return failure(std::move(operation) + ": could not open path");
    }

    core::Result<void, Error> ensureWritable(const File& file) {
      if (!file.writable()) {
        return std::unexpected(Error{ErrorCode::FileAccessDenied,
          "This file belongs to a read-only application directory"});
      }
      return {};
    }

    bool hasPrefix(const fs::path& path, const fs::path& root) {
      auto item = path.begin();
      for (auto part = root.begin(); part != root.end(); ++part, ++item) {
        if (item == path.end() || *item != *part) return false;
      }
      return true;
    }
  }  // namespace

  core::Result<File, Error> File::directory(Directory kind, std::string_view applicationId) {
    if ((kind == Directory::ApplicationStorage || kind == Directory::Cache)
      && (applicationId.empty() || applicationId.contains('\0')
        || applicationId.find('/') != std::string_view::npos
        || applicationId.find('\\') != std::string_view::npos
        || applicationId.find(':') != std::string_view::npos
        || applicationId == "." || applicationId == "..")) {
      return std::unexpected(Error{ErrorCode::InvalidFilePath,
        "Application storage requires a nonempty identifier that is not a path"});
    }
#if !defined(__ANDROID__) && !defined(__APPLE__)
    if (kind == Directory::Temporary) {
      std::error_code ec;
      auto path = fs::temp_directory_path(ec);
      if (ec) return std::unexpected(failure(ec, "Resolve temporary directory"));
      auto root = path;
      return File(std::move(path), std::move(root), true);
    }
#endif
    auto path = detail::nativeDirectory(kind, applicationId);
    if (!path) return std::unexpected(path.error());
    auto root = *path;
    return File(std::move(*path), std::move(root), kind != Directory::Application);
  }

  core::Result<File, Error> File::applicationDirectory(fs::path root) {
    if (root.empty() || !root.is_absolute()) {
      return std::unexpected(Error{ErrorCode::InvalidFilePath,
        "Application resource directory must be an absolute path"});
    }
    auto base = root;
    return File(std::move(root), std::move(base), false);
  }

  core::Result<void, Error> File::ensureContained() const {
    std::error_code ec;
    const auto root = fs::weakly_canonical(root_, ec);
    if (ec) return std::unexpected(failure(ec, "Resolve file root"));
    const auto linkStatus = fs::symlink_status(path_, ec);
    fs::path path;
    if (!ec && fs::is_symlink(linkStatus)) {
      path = fs::weakly_canonical(path_, ec);
    } else if (!ec && fs::exists(linkStatus)) {
      path = fs::canonical(path_, ec);
    } else if ((!ec && !fs::exists(linkStatus))
      || ec == std::errc::no_such_file_or_directory) {
      ec.clear();
      const auto parent = fs::weakly_canonical(path_.parent_path(), ec);
      if (!ec) path = parent / path_.filename();
    }
    if (ec) return std::unexpected(failure(ec, "Resolve file path"));
    if (!hasPrefix(path, root)) {
      return std::unexpected(Error{ErrorCode::InvalidFilePath,
        "Resolved path escapes its standard directory through a symbolic link"});
    }
    return {};
  }

  core::Result<File, Error> File::child(fs::path relative) const {
    if (relative.is_absolute() || relative.has_root_name() || relative.has_root_directory()) {
      return std::unexpected(Error{ErrorCode::InvalidFilePath, "Child path must be relative"});
    }
    for (const auto& part : relative) {
      if (part == "..") {
        return std::unexpected(Error{ErrorCode::InvalidFilePath,
          "Child path cannot traverse to a parent directory"});
      }
    }
    return File(path_ / relative.lexically_normal(), root_, writable_);
  }

  core::Result<bool, Error> File::exists() const {
    if (auto result = ensureContained(); !result) return std::unexpected(result.error());
    std::error_code ec;
    const bool found = fs::exists(path_, ec);
    if (ec) return std::unexpected(failure(ec, "Check path"));
    return found;
  }

  core::Result<Info, Error> File::info() const {
    if (auto result = ensureContained(); !result) return std::unexpected(result.error());
    std::error_code ec;
    const auto status = fs::status(path_, ec);
    if (ec) return std::unexpected(failure(ec, "Read path metadata"));
    if (!fs::exists(status)) {
      return std::unexpected(Error{ErrorCode::FileNotFound, "Path does not exist"});
    }
    Info result;
    result.directory = fs::is_directory(status);
    if (!result.directory) {
      result.size = fs::file_size(path_, ec);
      if (ec) return std::unexpected(failure(ec, "Read file size"));
    }
    result.modified = fs::last_write_time(path_, ec);
    if (ec) return std::unexpected(failure(ec, "Read modification time"));
    return result;
  }

  core::Result<std::vector<File>, Error> File::list() const {
    if (auto result = ensureContained(); !result) return std::unexpected(result.error());
    std::error_code ec;
    fs::directory_iterator item(path_, ec), end;
    if (ec) return std::unexpected(failure(ec, "List directory"));
    std::vector<File> result;
    for (; item != end; item.increment(ec)) {
      if (ec) return std::unexpected(failure(ec, "List directory"));
      result.push_back(File(item->path(), root_, writable_));
    }
    return result;
  }

  core::Result<void, Error> File::createDirectories() const {
    if (auto result = ensureWritable(*this); !result) return result;
    if (auto result = ensureContained(); !result) return result;
    std::error_code ec;
    fs::create_directories(path_, ec);
    if (ec) return std::unexpected(failure(ec, "Create directories"));
    return {};
  }

  core::Result<std::vector<std::byte>, Error> File::readBytes() const {
    if (auto result = ensureContained(); !result) return std::unexpected(result.error());
    errno = 0;
    std::ifstream input(path_, std::ios::binary | std::ios::ate);
    if (!input) {
      return std::unexpected(openFailure(path_, "Open file for reading"));
    }
    const auto end = input.tellg();
    if (end < 0) return std::unexpected(failure("Could not determine file size"));
    std::vector<std::byte> bytes(static_cast<size_t>(end));
    input.seekg(0);
    if (!bytes.empty()) input.read(reinterpret_cast<char*>(bytes.data()), end);
    if (!input && !bytes.empty()) return std::unexpected(failure("Could not read complete file"));
    return bytes;
  }

  core::Result<std::string, Error> File::readText() const {
    auto bytes = readBytes();
    if (!bytes) return std::unexpected(bytes.error());
    if (bytes->empty()) return std::string{};
    return std::string(reinterpret_cast<const char*>(bytes->data()), bytes->size());
  }

  core::Result<void, Error> File::writeBytes(std::span<const std::byte> bytes) const {
    if (auto result = ensureWritable(*this); !result) return result;
    if (auto result = ensureContained(); !result) return result;
    errno = 0;
    std::ofstream output(path_, std::ios::binary | std::ios::trunc);
    if (!output) return std::unexpected(openFailure(path_, "Open file for writing"));
    if (!bytes.empty()) output.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    if (!output) return std::unexpected(failure("Could not write complete file"));
    return {};
  }

  core::Result<void, Error> File::writeText(std::string_view text) const {
    return writeBytes(std::as_bytes(std::span(text.data(), text.size())));
  }

  core::Result<void, Error> File::copyTo(const File& destination, bool overwrite) const {
    if (auto result = ensureWritable(destination); !result) return result;
    if (auto result = ensureContained(); !result) return result;
    if (auto result = destination.ensureContained(); !result) return result;
    std::error_code ec;
    const auto option = overwrite ? fs::copy_options::overwrite_existing : fs::copy_options::none;
    fs::copy_file(path_, destination.path_, option, ec);
    if (ec) return std::unexpected(failure(ec, "Copy file"));
    return {};
  }

  core::Result<void, Error> File::moveTo(const File& destination, bool overwrite) const {
    if (auto result = ensureWritable(destination); !result) return result;
    if (auto result = ensureContained(); !result) return result;
    if (auto result = destination.ensureContained(); !result) return result;
    std::error_code ec;
    if (overwrite) {
      fs::copy_file(path_, destination.path_, fs::copy_options::overwrite_existing, ec);
      if (ec) return std::unexpected(failure(ec, "Move file"));
      fs::remove(path_, ec);
      if (ec) return std::unexpected(failure(ec, "Remove moved source"));
      return {};
    }
    if (fs::exists(destination.path_, ec)) {
      return std::unexpected(Error{ErrorCode::FileOperationFailed,
        "Move destination already exists"});
    }
    if (ec) return std::unexpected(failure(ec, "Check move destination"));
    fs::rename(path_, destination.path_, ec);
    if (ec) return std::unexpected(failure(ec, "Move file"));
    return {};
  }

  core::Result<void, Error> File::remove() const {
    if (auto result = ensureWritable(*this); !result) return result;
    if (auto result = ensureContained(); !result) return result;
    std::error_code ec;
    if (!fs::remove(path_, ec) && !ec) {
      return std::unexpected(Error{ErrorCode::FileNotFound, "Path does not exist"});
    }
    if (ec) return std::unexpected(failure(ec, "Remove file"));
    return {};
  }
}  // namespace ladybyte::platform::files
