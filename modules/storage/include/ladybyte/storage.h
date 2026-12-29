#pragma once

#include <ladybyte/storage/export.h>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace ladybyte::storage {
  enum class ErrorCode { InvalidArgument, Database, Unavailable, Conflict, Quota, Busy, TooLarge };
  struct Error {
    ErrorCode code;
    std::string message;
    int sqliteCode{};
  };
  template<class T> using Result = std::expected<T, Error>;
  using Blob = std::vector<std::byte>;
  using Value = std::variant<std::nullptr_t, std::int64_t, double, std::string, Blob>;
  struct Column {
    std::string name;
    Value value;
  };
  using Row = std::vector<Column>;
  using Rows = std::vector<Row>;

  namespace detail { struct Connection; }

  /// A move-only local SQLite connection. Never syncs to a server.
  /// Use the same application ID and lowercase database name everywhere.
  /// Main-thread use: callbacks may run inline on native; on Web they run
  /// asynchronously when IndexedDB transactions complete.
  class LB_STORAGE_API Database {
    std::shared_ptr<detail::Connection> connection_;
    explicit Database(std::shared_ptr<detail::Connection>);
    friend struct detail::Connection;
  public:
    using OpenCallback = std::function<void(Result<Database>)>;
    using FlushCallback = std::function<void(Result<void>)>;

    Database(Database&&) noexcept;
    Database& operator=(Database&&) noexcept;
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;
    ~Database();

    /// Open a private per-user, per-app database. Callback fires once.
    /// No implicit in-memory fallback when persistent storage is unavailable.
    static void openUser(std::string_view appId, std::string_view name, OpenCallback callback);

    /// For unit tests or temporary working data, with no persistence.
    static Result<Database> memory();

    /// Execute exactly one SQL statement; parameter bindings are separate
    /// from SQL source. Use BEGIN/COMMIT/ROLLBACK for transactions.
    Result<std::int64_t> execute(std::string_view sql, std::span<const Value> parameters = {});
    Result<Rows> query(std::string_view sql, std::span<const Value> parameters = {});
    Result<std::int64_t> lastInsertRowId() const;

    /// Native commits are already persistent. Web snapshots committed SQLite
    /// data atomically into IndexedDB. A successful callback is the durability
    /// boundary; quota/conflicts are errors, never silently overwritten.
    /// Do not issue writes while flush is in progress. Pending flushes retain
    /// their database even if the caller moves or destroys this handle.
    void flush(FlushCallback callback);
  };
}
