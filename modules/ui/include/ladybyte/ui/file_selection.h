#pragma once
#include <ladybyte/core/events/event.h>
#include <ladybyte/core/result.h>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace ladybyte::ui {
  /// An opaque, read-only grant to one user-selected file. Copies retain access.
  /// No path, URL, write, directory traversal, or automatic upload is exposed.
  class SelectedFile {
    public:
      using Bytes = std::vector<std::byte>;
      using ReadResult = core::Result<Bytes, std::string>;
      using Completion = std::function<void(ReadResult)>;
      using Reader = std::function<void(std::uint64_t, std::size_t, Completion)>;
      static constexpr std::size_t maxReadSize = 1024 * 1024;
      struct Metadata {
        std::string name, mediaType;
        std::optional<std::uint64_t> size;
      };
      // Backend extension point: only construct grants obtained from the OS/user.
      SelectedFile(Metadata metadata, Reader reader)
        : grant_(std::make_shared<Grant>(Grant{std::move(metadata), std::move(reader)})) {
        if (!grant_->read || grant_->metadata.name.empty()
          || grant_->metadata.name.find('/') != std::string::npos)
          throw std::invalid_argument("Invalid selected file grant");
      }
      const Metadata& metadata() const noexcept { return grant_->metadata; }
      void read(std::uint64_t offset, std::size_t count, Completion done) const {
        if (!done) throw std::invalid_argument("Missing file read completion");
        if (count > maxReadSize || offset > UINT64_MAX - count) {
          done(std::unexpected("File read exceeds bounded range")); return;
        }
        // Keep the grant alive until even an asynchronous read completes.
        const auto grant = grant_;
        grant->read(offset, count, [grant, done=std::move(done), count](ReadResult result) mutable {
          if (result && result->size() > count) done(std::unexpected("Invalid file read result"));
          else done(std::move(result));
        });
      }
      bool operator==(const SelectedFile&) const = default;
    private:
      struct Grant { Metadata metadata; Reader read; };
      std::shared_ptr<const Grant> grant_;
  };
  using SelectedFiles = std::vector<SelectedFile>;
  struct FilesChanged final : core::Event {
    explicit FilesChanged(SelectedFiles files) : files(std::move(files)) {}
    SelectedFiles files;
  };
  struct FileSelectionCancelled final : core::Event {};
  struct FileSelectionFailed final : core::Event {
    explicit FileSelectionFailed(std::string message) : message(std::move(message)) {}
    std::string message;
  };
  struct FileSelectionOptions {
    std::string accept;  // comma-separated HTML extensions/MIME hints
    bool multiple{};
  };
  using FileSelectionResult = core::Result<std::optional<SelectedFiles>, std::string>;
  using FileSelectionCompletion = std::function<void(FileSelectionResult)>;
  namespace detail {
    inline void validateAccept(const std::string& value) {
      if (value.find_first_of("\r\n\0", 0, 3) != std::string::npos)
        throw std::invalid_argument("Invalid file type filter");
    }
    class FileSelectionModel {
      public:
        const SelectedFiles& files() const { return files_; }
        bool multiple() const { return options_.multiple; }
        const std::string& accept() const { return options_.accept; }
        bool choosing() const { return choosing_; }
        void setMultiple(bool value) {
          if (options_.multiple == value) return;
          options_.multiple = value;
          if (!value && files_.size()>1) files_.clear();
          fileOptionsChanged();
        }
        void setAccept(std::string value) {
          validateAccept(value);
          if (options_.accept == value) return;
          options_.accept=std::move(value); fileOptionsChanged();
        }
        void clear() {
          ++generation_; choosing_=false; files_.clear(); fileSelectionChanged();
        }
      protected:
        FileSelectionOptions options_;
        SelectedFiles files_;
        bool choosing_{};
        std::uint64_t generation_{};
        virtual void fileOptionsChanged() = 0;
        virtual void fileSelectionChanged() = 0;
        std::uint64_t beginSelection() { choosing_=true; return ++generation_; }
        bool validSelection(std::uint64_t generation) const { return generation == generation_; }
        bool applySelection(FileSelectionResult& result) {
          choosing_=false;
          if (result && *result && (!options_.multiple && (**result).size()>1))
            result=std::unexpected("Chooser returned multiple files in single mode");
          if (result && *result) { files_=std::move(**result); fileSelectionChanged(); return true; }
          return false;
        }
    };
  }
}
